# task BH1 run 3: Spin with Kepler and Doppler, Photon ring, Disk heat and turbulence, Hawking, Orbit and Inspiral
# (contract 2.4 to 2.7). docs/black-hole-dsp.md section 3 is the written form of this file; the constants C3 are the
# decided ones. The engine here is Live in stereo: the control law listens to the mono sum, everything else runs per
# channel. Everything of this file sits BETWEEN pass 1 and pass 2 (per band, where the bands exist) or is added after
# pass 2 (ring, ghost, orbit, Hawking). Every part is exactly off at its zero setting and exactly absent while a band
# is kept (r = 1), so attacks never change.
import numpy as np
from numba import njit
from scipy import signal
import bhcore as B, bhfall as F

SR = 44100

C3 = dict(
    w_pow=0.5,                    # the fall weight of Spin, Heat and Turbulence: ws = (1 - r)^0.5, smoothed with the close time
    w_reset=0.005,                # the spin phase goes back to 0 (front, centre) while the smoothed weight is under this
    kep_in=0.5,                   # Kepler: rate x ((r + 0.5) / 1.5)^-1.5: r = 1 is the last stable orbit (3 r_s), r = 0 the horizon (r_s)
    spin_cap=40.0,                # Hz
    haas=0.0004, haas_per=0.25,   # the far ear hears the falling part late: min(0.4 ms, a quarter of the band's period)
    dop_tau=0.003, dop_tf=0.0044,     # Doppler lag depth = min(3 ms, 4.4 ms Hz / rate): +-16 cents x rate, at most +-24 cents
    dop_db=1.5, dop_shelf_db=3.0, dop_f0=500.0, dop_oct=3.0,   # approaching side +1.5 dB, and up to +3 dB more from 500 Hz to 4 kHz
    wide=0.3,                     # Width over 100 %: the far channel gets the near one's gain x -0.3 x (Width - 100) / 100
    heat_d=6.0, heat_c=1.6,       # Heat: drive D = 6 x Heat x ws; level made up by sqrt(1 + (D / 1.6)^2)
    heat_rel=(4.0, 0.005, 0.060), # Heat's own envelope: instant up, release clamp(4 / fc, 5 ms, 60 ms)
    turb_db=6.0, turb_per=0.1, turb_lag=0.0015, turb_hz=4.0, turb_fast=2.0,  # Turbulence 100 %: +-6 dB, lag wobble of a tenth of the band's period (at most 1.5 ms), 4 Hz (kept) to 12 Hz (horizon)
    atk_full=0.008, atk_fade=0.024,   # the attack that the photon ring copies: 8 ms whole, then a half-cosine to 0 over 24 ms
    gap_ratio=0.6, gap_min=0.001, # copy n comes gap x 0.6^(n-1) after copy n-1, never closer than 1 ms
    glow_f=8000.0, glow_mass=75.0, glow_q=10.0, glow_gain=8.0,   # Glow: a band pass at 8 kHz x 2^(-Mass / 75), Q 10, x 8 at 100 %
    hawk_f=(40.0, 4000.0), hawk_n=(500.0, 8000.0), hawk_nq=0.8, hawk_namt=0.7, hawk_env=(0.005, 0.050),
    cap_bump=4.0,                 # Capture takes each band x 4 r (1 - r): the part that is on its way in, whatever Depth is
    orb_xf=0.010, orb_min=0.001, orb_rmax=8.0, orb_k=3.75,   # Inspiral: merge time = 3.75 x Period / (Inspiral / 100)
    orb_amp=2.0 / 3.0, orb_amp_max=4.0,   # the chirp grows as (Period / loop length)^(2/3), at most x 4 (12 dB)
)

D3 = dict(spin=0, srate=0.5, kepler=50, dopp=30, swid=100, sdir='Right', heat=0, turb=10, ring=0, orbits=0, pgap=40,
          pfade=13.6, glow=0, hawk=-90, htemp=50, hdel=0, hout=0, cap=0, oper=250, odec=6, insp=0, listen='All')


@njit(cache=True)
def spin_ctl(R, TR, rate, kep, sr, cap, c_in, w_pow, c_open, c_close, w_reset, turb_hz, turb_fast):
    """Per band: the smoothed fall weight, the spin phase (0 = front centre), its rate, and the turbulence noise (0..1)."""
    K, n = R.shape
    W = np.empty((K, n)); PH = np.empty((K, n)); FR = np.empty((K, n)); TN = np.empty((K, n))
    for k in range(K):
        ph = 0.0; ws = 0.0
        seed = np.uint32(k * 2654435761 + 12345); a = 0.5; b = 0.5; tp = 1.0
        ext = False
        for i in range(n):
            r = R[k, i]
            if TR[k, i] != 0:
                ext = TR[k, i] == 3
            wt = (1.0 - r) ** w_pow
            ws += (wt - ws) * (c_close[k] if (wt > ws or ext) else c_open)     # mirrors the gain smoother of 1.4
            f = rate * (1.0 + kep * (((r + c_in) / (1.0 + c_in)) ** -1.5 - 1.0))
            if f > cap:
                f = cap
            if ws < w_reset:
                ph = 0.0
            else:
                ph += f / sr
                if ph >= 1.0:
                    ph -= 1.0
            # value noise: a new random target every 1 / rate seconds, cosine between
            tp += turb_hz * (1.0 + turb_fast * (1.0 - r)) / sr
            if tp >= 1.0:
                tp -= 1.0; a = b
                seed = np.uint32(seed * np.uint32(1664525) + np.uint32(1013904223)); b = seed / 4294967296.0
            TN[k, i] = a + (b - a) * (0.5 - 0.5 * np.cos(np.pi * tp))
            W[k, i] = ws; PH[k, i] = ph; FR[k, i] = f
    return W, PH, FR, TN


@njit(cache=True)
def heat_env(X, c_rel):
    """Peak follower per band on max(|L|, |R|): instant up, one-pole down."""
    K, n = X.shape; E = np.empty((K, n))
    for k in range(K):
        e = 0.0
        for i in range(n):
            a = X[k, i]
            e = a if a > e else e + (a - e) * c_rel[k]
            E[k, i] = e
    return E


@njit(cache=True)
def orbit_loop(Fd, EV, P0, fb, tc, xf, dmin, rmax):
    """The capture loop. Fd [2, n] what is fed in, EV [n] 1 where a new hit starts. One delay line per channel with
    feedback fb; its length follows P0 (1 - t / tc)^(3/8) from each hit (tc = 0: it never shrinks); at the merger the
    loop fades out in xf samples and stays silent until the next hit. Returns the loop's output and its length."""
    n = Fd.shape[1]; buf = np.zeros((2, n)); out = np.zeros((2, n)); DD = np.zeros(n)
    t = 0.0; dA = P0; dB = P0; gA = 1.0; gB = 0.0; mg = 1.0; merged = False
    for i in range(n):
        if EV[i] != 0:
            if merged or abs(dA - P0) > 0.5:
                dB = dA; gB = gA * mg; gA = 0.0; merged = False; mg = 1.0
            t = 0.0; dA = P0
        if tc > 0.0 and not merged:
            tau = t / tc
            if tau < 1.0:
                dA = P0 * (1.0 - tau) ** 0.375
                ratio = 1.0 + 0.375 * (P0 / tc) * (1.0 - tau) ** -0.625
            else:
                ratio = 1e9
            if dA <= dmin or ratio >= rmax:
                merged = True
                if dA < dmin:
                    dA = dmin
        t += 1.0
        if merged:
            mg = mg - 1.0 / xf if mg - 1.0 / xf > 0.0 else 0.0
        if gA < 1.0:
            gA = gA + 1.0 / xf if gA + 1.0 / xf < 1.0 else 1.0
        if gB > 0.0:
            gB = gB - 1.0 / xf if gB - 1.0 / xf > 0.0 else 0.0
        for c in range(2):
            v = 0.0
            if gA * mg > 0.0:
                v += gA * mg * F._rd(buf[c], i - dA)
            if gB > 0.0:
                v += gB * F._rd(buf[c], i - dB)
            out[c, i] = v; buf[c, i] = Fd[c, i] + fb * v
        DD[i] = dA if not merged else 0.0
    return out, DD


def _delay(x, n):
    n = int(round(n))
    return x if n <= 0 else np.concatenate([np.zeros(x.shape[:-1] + (n,)), x[..., :-n]], axis=-1)


def ring_times(P, sr=SR, c=C3):
    """Arrival times (samples) of the photon ring's copies 1..6."""
    g = P['pgap'] / 1000.0; t = 0.0; out = []
    for j in range(6):
        t += max(g * c['gap_ratio'] ** j, c['gap_min']); out.append(int(round(t * sr)))
    return out


def live3(x, P, sr=SR, c=C3, want=False, seed=1):
    """x: [n] (mono, played on both channels) or [2, n]. Returns [2, n] (and the parts when want)."""
    P = {**B.DEFAULTS, **F.D2, **D3, **P}
    assert P['pol'] == 'Black', 'the run 3 prototype covers Polarity Black'
    xs = np.vstack([x, x]) if x.ndim == 1 else x
    n = xs.shape[1]; mono = xs.mean(axis=0)
    K = int(np.clip(P['grain'], 8, B.C['live_max']))
    edges = B.live_edges(K); fc = B.band_centres(edges, sr)
    G, Rraw, ON = B.run_ctl(np.abs(B.lr4_split(mono, edges, sr)), float(sr), fc, P, pw=0.5)
    R = F.r_eff(Rraw, P)                                     # sections 2 and 3 use r' (Mass scales the depth of the fall)
    c_close = B._coef(B.clamp3(*B.C['close'], fc), sr)
    W, PH, FR, TN = spin_ctl(np.ascontiguousarray(R), np.ascontiguousarray(ON).astype(np.uint8), float(P['srate']), P['kepler'] / 100.0, float(sr), c['spin_cap'],
                             c['kep_in'], c['w_pow'], B._coef(B.C['open_s'], sr), c_close, c['w_reset'], c['turb_hz'], c['turb_fast'])
    sp = P['spin'] / 100.0; dp = P['dopp'] / 100.0 * (1.0 if sp > 0 else 0.0); tb = P['turb'] / 100.0
    dirs = dict(Right=np.ones(K), Left=-np.ones(K), Both=np.where(np.arange(K) % 2 == 0, 1.0, -1.0))[P['sdir']][:, None]
    sn = np.sin(2 * np.pi * PH); cs = np.cos(2 * np.pi * PH)
    xpos = dirs * sn                                         # -1 left .. +1 right
    a = sp * W                                               # how much of the band is in the swirl
    # lags carried by the heads (samples): Doppler (distance), Haas (the far ear), Turbulence
    Wr = (1 - R) ** c['w_pow']                               # the lags use the unsmoothed weight: 0 at once at a trigger,
    lag = dp * np.minimum(c['dop_tau'], c['dop_tf'] / np.maximum(FR, 1e-3)) * 0.5 * (1 - cs) * Wr * sr \
        + tb * np.minimum(c['turb_lag'], c['turb_per'] / fc)[:, None] * Wr * TN * sr      # the head switch of 2.2 step 3 takes care of the jump
    hz = np.minimum(c['haas'], c['haas_per'] / fc)[:, None] * sr * sp * Wr
    OX = [lag + hz * np.maximum(0, xpos), lag + hz * np.maximum(0, -xpos)]
    dimg = F.dim_s(R, fc, P, sr)
    rg = np.sqrt(G * dimg)                                   # q of sections 1 and 2 (with Dim)
    # Hd[o][i]: input channel i's bands read with output channel o's lags (the circle's mid needs both inputs at one lag)
    Hd = [[None, None], [None, None]]; raw = []; ghk = []
    same = x.ndim == 1
    for o in range(2):
        Bd, _, ex = F.fall(xs[o], P, G, R, ON, edges, fc, sr, OX=OX[o])
        Hd[o][o] = Bd; raw.append(ex['Bk']); ghk.append(ex['GHK'])
        Hd[o][1 - o] = Bd if same else (F.fall(xs[1 - o], P, G, R, ON, edges, fc, sr, OX=OX[o])[0] if sp > 0 else Bd)
    # Heat: a level-free saturation per band (its own envelope sets the drive point), only in the falling part
    if P['heat'] > 0:
        env = heat_env(np.maximum(np.abs(Hd[0][0]), np.abs(Hd[1][1])), B._coef(B.clamp3(*c['heat_rel'], fc), sr))
        D = c['heat_d'] * P['heat'] / 100.0 * W
        done = {}
        for o in range(2):
            for i in range(2):
                if id(Hd[o][i]) not in done:
                    v = D * Hd[o][i] / np.maximum(env, 1e-6)
                    sh = np.where(np.abs(v) > 1e-4, np.tanh(v) / np.where(np.abs(v) > 1e-4, v, 1.0), 1.0)
                    done[id(Hd[o][i])] = Hd[o][i] * sh * np.sqrt(1 + (D / c['heat_c']) ** 2)
        Hd = [[done[id(Hd[o][i])] for i in range(2)] for o in range(2)]
    # gains between the passes: Turbulence, Doppler beaming, the circle
    shelf = np.clip(np.log2(fc / c['dop_f0']) / c['dop_oct'], 0, 1)[:, None]
    mid = 10 ** ((tb * c['turb_db'] * W * (2 * TN - 1) + dp * W * (-sn) * (c['dop_db'] + c['dop_shelf_db'] * shelf)) / 20)
    wd = min(P['swid'] / 100.0, 1.0); wx = max(P['swid'] / 100.0 - 1.0, 0.0) * c['wide']
    th = np.pi / 4 * (1 + wd * xpos)
    gl = np.sqrt(2) * np.cos(th); gr = np.sqrt(2) * np.sin(th)
    gl, gr = gl - wx * gr * np.abs(xpos), gr - wx * gl * np.abs(xpos)
    Pk = [mid * ((1 - a) * Hd[0][0] + a * gl * 0.5 * (Hd[0][0] + Hd[0][1])),
          mid * ((1 - a) * Hd[1][1] + a * gr * 0.5 * (Hd[1][0] + Hd[1][1]))]              # the bands after the circle
    core = np.stack([F.pass2(np.sum(rg * Pk[ch], axis=0), rg, edges, sr) for ch in range(2)])
    # ghosts (Freeze) count as falling: each band's ghost sits on the circle at the horizon's rate, spread by a fixed pattern
    ghost = np.zeros((2, n))
    if P['hang'] > -90:
        fh = min(P['srate'] * (1 + P['kepler'] / 100.0 * (((c['kep_in']) / (1 + c['kep_in'])) ** -1.5 - 1)), c['spin_cap'])
        pg = 2 * np.pi * (np.arange(n)[None, :] * fh / sr + F.smear_hash(K)[:, None])
        thg = np.pi / 4 * (1 + wd * dirs * np.sin(pg))
        ghost[0] = np.sum(ghk[0] * (1 - sp) + sp * np.sqrt(2) * np.cos(thg) * 0.5 * (ghk[0] + ghk[1]), axis=0)
        ghost[1] = np.sum(ghk[1] * (1 - sp) + sp * np.sqrt(2) * np.sin(thg) * 0.5 * (ghk[0] + ghk[1]), axis=0)
    # the photon ring: copies of the kept attack
    since = np.empty((K, n));
    for k in range(K):
        idx = np.where(ON[k] != 0, np.arange(n), -10 ** 9); since[k] = np.arange(n) - np.maximum.accumulate(idx)
    ts = since / sr
    wa = np.where(ts < c['atk_full'], 1.0, np.where(ts < c['atk_full'] + c['atk_fade'], 0.5 + 0.5 * np.cos(np.pi * (ts - c['atk_full']) / c['atk_fade']), 0.0))
    A = np.stack([np.sum(wa * G * raw[ch], axis=0) for ch in range(2)])
    e = 10 ** (P['ring'] / 20); fd = 10 ** (-P['pfade'] / 20)
    cop = np.zeros((2, n))
    for j, tn in enumerate(ring_times(P, sr, c)):
        gj = float(np.clip(P['orbits'] - j, 0, 1)) * fd ** (j + 1)
        if gj > 0:
            cop += gj * _delay(A, tn)
    ring = (e - 1) * A + e * cop
    if P['glow'] > 0:
        fg = c['glow_f'] * 2.0 ** (-P['mass'] / c['glow_mass'])
        bb, ab = signal.iirpeak(fg, c['glow_q'], fs=sr)
        ring = ring + P['glow'] / 100.0 * c['glow_gain'] * signal.lfilter(bb, ab, e * (A + cop), axis=1)
    # Orbit: the part on its way in, caught in a loop
    orbit = np.zeros((2, n)); DD = np.zeros(n)
    if P['cap'] > 0:
        bump = c['cap_bump'] * Rraw * (1 - Rraw) * min(P['mass'] / 100.0, 1.0) * dimg
        fbk = 10 ** (-P['odec'] / 20)
        Fd = P['cap'] / 100.0 * np.sqrt(1 - fbk ** 2) * np.stack([np.sum(bump * Pk[ch], axis=0) for ch in range(2)])
        anyon = (ON != 0).any(axis=0); lock = int(B.C['lock_s'] * sr)
        EV = np.zeros(n, np.uint8); last = -lock
        for i in np.nonzero(anyon)[0]:
            if i - last >= lock:
                EV[i] = 1
            last = i
        P0 = P['oper'] / 1000.0 * sr
        tc = c['orb_k'] * P0 / (P['insp'] / 100.0) if P['insp'] > 0 else 0.0
        orbit, DD = orbit_loop(Fd, EV, P0, fbk, tc, c['orb_xf'] * sr, c['orb_min'] * sr, c['orb_rmax'])
        if tc > 0:
            orbit = orbit * np.minimum((P0 / np.maximum(_last_valid(DD), 1.0)) ** c['orb_amp'], c['orb_amp_max'])
    # Hawking: what was swallowed (the complement of the gains on the raw bands), hot or cold, late or not
    sw = np.stack([np.sum((1 - rg ** 2) * raw[ch], axis=0) for ch in range(2)])
    hawk = np.zeros((2, n))
    if P['hawk'] > -90:
        tau = float(np.clip(P['htemp'] / 100.0 * 2.0 ** ((60.0 - P['mass']) / 60.0), 0, 1))
        hp = signal.butter(2, c['hawk_f'][0] * (c['hawk_f'][1] / c['hawk_f'][0]) ** tau, 'high', fs=sr, output='sos')
        h = signal.sosfilt(hp, sw, axis=1)
        ev = np.abs(h).mean(axis=0)
        ca, cr = B._coef(c['hawk_env'][0], sr), B._coef(c['hawk_env'][1], sr)
        envh = _follow(ev, ca, cr)
        fn = c['hawk_n'][0] * (c['hawk_n'][1] / c['hawk_n'][0]) ** tau
        nz = np.random.default_rng(seed).uniform(-1, 1, (2, n)) * np.sqrt(3)       # white, RMS 1
        bn = signal.butter(1, [fn / 2 ** (0.5 / c['hawk_nq']), min(fn * 2 ** (0.5 / c['hawk_nq']), 0.45 * sr)], 'band', fs=sr, output='sos')
        nz = signal.sosfilt(bn, nz, axis=1); nz /= np.sqrt(np.mean(nz ** 2))
        hawk = 10 ** (P['hawk'] / 20) * _delay(h + c['hawk_namt'] * tau * envh * nz, P['hdel'] / 1000.0 * sr)
    if P['listen'] == 'Kept':
        y = core + ring
    elif P['listen'] == 'Swallowed':
        y = sw
    else:
        y = core + ring + ghost + orbit + (hawk if not P['hout'] else 0)
    if want:
        return y, dict(G=G, R=R, ON=ON, W=W, PH=PH, FR=FR, TN=TN, fc=fc, core=core, ring=ring, A=A, ghost=ghost,
                       orbit=orbit, DD=DD, hawk=hawk, sw=sw, xpos=xpos)
    return y


def _last_valid(DD):
    """The loop length, holding its last value through the merger's fade (where DD reads 0)."""
    idx = np.maximum.accumulate(np.where(DD > 0, np.arange(len(DD)), 0))
    return np.where(DD[idx] > 0, DD[idx], DD.max() if DD.max() > 0 else 1.0)


@njit(cache=True)
def _follow(v, ca, cr):
    out = np.empty(len(v)); s = 0.0
    for i in range(len(v)):
        s += (v[i] - s) * (ca if v[i] > s else cr); out[i] = s
    return out
