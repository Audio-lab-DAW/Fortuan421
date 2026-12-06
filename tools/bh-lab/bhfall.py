# task BH1 run 2: Redshift and time dilation, Dim, Tidal smear and tear, Freeze, White hole (contract 2.2, 2.3, 2.8).
# docs/black-hole-dsp.md section 2 is the written form of this file; the constants C2 are the decided ones.
#
# Decided: way B. The 'fall bank': the K raw bands of the Live bank's pass 1 (they sum to exactly the input), each
# read through its own delay line by a head that falls behind (pitch ratio = 1 - d(delay)/dt). Live: the bank sits
# between pass 1 and pass 2. Deep: the same bank sits in front of the STFT. Way A (a phase-vocoder shift per bin
# group inside the STFT, deepA below) is kept only for the comparison.
import numpy as np
from numba import njit
from scipy import signal
import bhcore as B

SR = 44100

C2 = dict(
    cap_lo=0.010, cap_hi=0.500,   # Dilate: the head may fall behind by 10 ms (0 %) to 500 ms (100 %), exponential
    splice_s=0.012,               # a splice jumps a whole number of the band's periods, about 12 ms (at least 1 period)
    splice_xf=0.008,              # splice crossfade (raised cosine, equal gain), at most half the jump
    trig_in=0.0005, trig_out=0.0005,  # at a trigger: the new head (delay 0) fades in 0.5 ms, the old one out 0.5 ms
    blue_guard=0.005,             # Blueshift: a splice never reads earlier than 5 ms after the trigger
    smear_max=0.080,              # Smear 100 %: bands lag up to 80 ms more at the horizon; amount = (Smear/100)^2
    tear_cents=50.0,              # Tear 100 %: neighbouring bands +50 / -50 cents at the horizon
    dim_top=18000.0, dim_bot=60.0,    # Dim 100 %: the low pass closes from 18 kHz to 60 Hz at the horizon
    dimb_bot=20.0, dimb_top=2000.0,   # Blueshift: a high pass opens from 20 Hz to 2 kHz
    grain_s=0.070,                # Freeze: the frozen grain is about 70 ms, an even number of the band's periods
    grain_wait=0.010,             # ... taken no sooner than its length + 10 ms after the trigger
    hang_in=0.010, hang_swap=0.005,   # the ghost fades in 10 ms; an old ghost fades out 5 ms before the new grain
    hang_boost_db=36.0, hang_gate_db=-80.0,   # the grain is brought to Hang under the band's peak, by at most 36 dB
    white_la=0.500,               # White hole: look-ahead = the longest fall time, at most 500 ms
)

D2 = dict(shift=12, bend=1.0, dim=50, dilate=30, blue=0, smear=20, tear=0, hang=-90, linger=2.0, pol='Black')


@njit(cache=True)
def smooth(A, c_open, c_close):
    """The one-pole of the control law's step 5 (opens fast, closes with the band's close time)."""
    out = np.empty_like(A)
    for k in range(A.shape[0]):
        s = A[k, 0]
        for i in range(A.shape[1]):
            a = A[k, i]; s += (a - s) * (c_open if a > s else c_close[k]); out[k, i] = s
    return out


def dim_s(R, fc, P, fs, c=None):
    """Dim's gain, smoothed as the engine does it (it multiplies the gain target before the smoother)."""
    if P['dim'] <= 0:
        return np.ones_like(R)
    return smooth(dim_gain(R, fc, P, c or C2), B._coef(B.C['open_s'], fs), B._coef(B.clamp3(*B.C['close'], fc), fs))


def r_end(P):
    """Run 3: Mass scales how deep the fall goes for everything in sections 2 and 3. They use r' = 1 - min(Mass, 100 %)
    x (1 - r): r' ends at 1 - Mass. At Mass 0 nothing sinks, dims or lags: the output is the input."""
    return 1.0 - min(P['mass'] / 100.0, 1.0)


def r_eff(R, P):
    return 1.0 - min(P['mass'] / 100.0, 1.0) * (1.0 - R)


def smear_hash(K):
    return np.mod(np.arange(K) * 0.6180339887, 1.0)


def dim_gain(R, fc, P, c=C2):
    """Per-band gain of Dim: a 12 dB/oct low pass whose cutoff sinks with the fall (Blueshift: a high pass that rises).
    Exactly 1 at r = 1."""
    a = P['dim'] / 100.0
    if a <= 0:
        return np.ones_like(R)
    w = 1 - R; f = fc[:, None]
    if not P['blue']:
        cut = c['dim_top'] * (c['dim_bot'] / c['dim_top']) ** (a * w)
        return np.sqrt((1 + (f / c['dim_top']) ** 4) / (1 + (f / cut) ** 4))
    cut = c['dimb_bot'] * (c['dimb_top'] / c['dimb_bot']) ** (a * w)
    return np.sqrt((1 + (c['dimb_bot'] / f) ** 4) / (1 + (cut / f) ** 4))


@njit(cache=True)
def _rd(buf, pos):
    """4-point Catmull-Rom read; a whole position returns the sample itself."""
    n = len(buf)
    i = int(np.floor(pos)); f = pos - i
    if i < 1 or i + 2 >= n:
        if i < 0 or i >= n:
            return 0.0
        return buf[i]
    if f == 0.0:
        return buf[i]
    a = buf[i - 1]; b = buf[i]; c = buf[i + 1]; d = buf[i + 2]
    return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)))


@njit(cache=True)
def best_lag(buf, pa, pb0, half, nwin, step, lo, hi):
    """The shift d (|d| <= half) for which the stretch ending at pb0 + d looks most like the stretch ending at pa
    (correlation over nwin samples, every 'step'-th sample; candidates must end inside lo..hi). 0 when none fits."""
    best = -1e30; bd = 0; found = False
    d = -half
    while d <= half:
        pb = pb0 + d
        if pb - nwin >= 0 and pb >= lo and pb <= hi and pa - nwin >= 0:
            s = 0.0; e = 1e-20
            j = 0
            while j < nwin:
                v = buf[pb - j]; s += buf[pa - j] * v; e += v * v
                j += step
            sc = s / np.sqrt(e)
            if sc > best:
                best = sc; bd = d; found = True
        d += step
    return bd if found else 0


@njit(cache=True)
def fall_bank(Bk, R, TR, G, sgn_shift, bend, tear, smear, dcap, Wn, xfn, n_in, n_out, n_ext, per, guard,
              white, U, Tw, ITAB, h, linger_n, Ln, wait_n, hin_n, swap_n, boost, gate, dimfloor, OX, r_end):
    """Bk [K, n] raw bands. R radii, TR trigger flags, G the collapse gains (for Freeze's capture point).
    OX [K, n]: extra lag in samples (run 3: Doppler, Haas, Turbulence), added to the smear offset.
    Returns the delayed bands, the ghost (Freeze) signal per band, the delay of head A in samples and the ghost's level."""
    K, n = Bk.shape
    OUT = np.zeros((K, n)); GH = np.zeros((K, n)); DL = np.zeros((K, n)); GL = np.zeros((K, n))
    nt = ITAB.shape[1] - 1
    for k in range(K):
        buf = Bk[k]
        dA = 0.0; dB = 0.0; gA = 1.0; gB = 0.0; rateB = 1.0; oB = 0.0
        mode = 0; cnt = 0; nb = n_out; xl = n_out   # 0 no fade, 1 trigger fade, 2 splice fade
        since = 1 << 40; pkb = 0.0
        # Freeze
        L = Ln[k]; LN = Ln[k]; loop = np.zeros(Ln[k] + int(per[k]) + 4); have = False; cap_done = True; pend = -1
        genv_t = 0; gnorm = 0.0; gphi = 0.0; grate = 1.0; gfade = 1.0
        o_prev = 0.0; rho_prev = 1.0; wait_sw = False
        for i in range(n):
            r = R[k, i]; since += 1
            w = (1.0 - r) ** bend if r < 1.0 else 0.0
            rho = 2.0 ** ((sgn_shift * w + tear[k] * w / 100.0) / 12.0)
            o = smear[k] * (1.0 - r) + OX[k, i]
            if not white:
                if TR[k, i] != 0:
                    since = 0; pkb = 0.0; cap_done = False
                    if TR[k, i] == 3 and mode == 2:
                        wait_sw = True            # an outside trigger waits for a running splice to end
                    elif dA + o_prev > 0.5 or mode != 0:
                        dB = dA; oB = o_prev; rateB = rho_prev; gB = gA; dA = 0.0; gA = 0.0; cnt = 0
                        if TR[k, i] == 3:             # grid or sidechain: the sound may be steady, so a slow equal-gain crossfade
                            mode = 3; xl = n_ext[k]
                        else:
                            mode = 1
                            nb = 0.5 * (dB + oB)      # the old head fades out in half its lag: it never reaches the new hit
                            nb = n_out if nb > n_out else (0.5 * n_in if nb < 0.5 * n_in else nb)
                    else:
                        dA = 0.0
                if wait_sw and mode == 0:
                    wait_sw = False
                    if dA + o_prev > 0.5:
                        dB = dA; oB = o_prev; rateB = rho_prev; gB = gA; dA = 0.0; gA = 0.0; cnt = 0; mode = 3; xl = n_ext[k]
                dA += 1.0 - rho
                if rho <= 1.0:
                    lim = dcap if dcap > Wn[k] + per[k] else Wn[k] + per[k]
                    if dA >= lim and mode == 0:
                        pa = int(i - (dA + o)); st = int(per[k] / 48.0) if per[k] >= 96.0 else 1
                        dl = best_lag(buf, pa, pa + int(Wn[k]), int(per[k] / 2) + 1, int(per[k]) if per[k] > 88.0 else 88, st, 0, i - 3)
                        dB = dA; oB = o; rateB = -1.0; gB = 1.0; dA -= int(Wn[k]) + dl; gA = 0.0; mode = 2; cnt = 0
                elif dA < 0.0:
                    if mode == 0 and since >= Wn[k] + per[k] + guard:
                        dA += rho - 1.0
                        pa = int(i - (dA + o)); st = int(per[k] / 48.0) if per[k] >= 96.0 else 1
                        dl = best_lag(buf, pa, pa - int(Wn[k]), int(per[k] / 2) + 1, int(per[k]) if per[k] > 88.0 else 88, st, i - since + int(guard), i - 3)
                        dB = dA; oB = o; rateB = -1.0; gB = 1.0; dA += int(Wn[k]) - dl; gA = 0.0; mode = 2; cnt = 0
                    else:
                        dA = 0.0
            else:
                u = U[k, i]
                if u < 1.0:
                    x = u * nt; j = int(x)
                    tgt = o - Tw[k] * (ITAB[k, j] + (ITAB[k, j + 1] - ITAB[k, j]) * (x - j) if j < nt else ITAB[k, nt])
                else:
                    tgt = 0.0
                o = 0.0
                if abs(tgt - dA) > 2.0:
                    dB = dA; oB = 0.0; rateB = 1.0; gB = gA; gA = 0.0; mode = 3; cnt = 0; xl = n_ext[k]
                dA = tgt
            if abs(buf[i]) > pkb and since < (1 << 39):
                pkb = abs(buf[i])
            # the two heads
            y = 0.0
            if gA > 0.0:
                y += gA * _rd(buf, i - (dA + o))
            if gB > 0.0:
                y += gB * _rd(buf, i - (dB + oB))
            if mode == 1:
                cnt += 1
                gA = gA + 1.0 / n_in if gA + 1.0 / n_in < 1.0 else 1.0
                gB = gB - 1.0 / nb if gB - 1.0 / nb > 0.0 else 0.0
                if rateB != 1.0:
                    dB += 1.0 - rateB
                    if dB + oB < 0.0:
                        dB = -oB
                if gA >= 1.0 and gB <= 0.0:
                    mode = 0
            elif mode >= 2:
                cnt += 1
                if mode == 2:
                    dB += 1.0 - rho
                else:
                    dB += 1.0 - rateB
                if dB + oB < 0.0:
                    dB = -oB
                p = cnt / (xfn[k] if mode == 2 else xl)
                if p >= 1.0:
                    gA = 1.0; gB = 0.0; mode = 0
                else:
                    gA = 0.5 - 0.5 * np.cos(np.pi * p); gB = 1.0 - gA
            OUT[k, i] = y; DL[k, i] = dA + o; o_prev = o; rho_prev = rho
            # Freeze: take the grain when the gain falls through Hang (or at the horizon), once per trigger
            if h > 0.0 and not white:
                if (not cap_done) and since >= LN + int(per[k]) + wait_n and (G[k, i] <= h or r <= r_end):
                    cap_done = True
                    pend = swap_n if have else 0
                if pend >= 0:
                    if pend > 0:
                        gfade = pend / swap_n; pend -= 1
                    else:
                        pend = -1
                        p_end = int(i - (dA + o)); s = 0.0
                        st = int(per[k] / 48.0) if per[k] >= 96.0 else 1
                        L = LN - 2 * best_lag(buf, p_end, p_end - LN // 2, int(per[k] / 2) + 1, LN // 2, st * 2, 0, i)
                        for q in range(L):
                            v = buf[p_end - L + q] if p_end - L + q >= 0 else 0.0
                            loop[q] = v; s += v * v
                        rms = np.sqrt(s / L)
                        if rms > gate:
                            gnorm = h * pkb / (1.41421356 * rms)
                            if gnorm > boost:
                                gnorm = boost
                            have = True; genv_t = 0; gphi = 0.0; grate = rho; gfade = 1.0
                        else:
                            have = False
                if have:
                    tt = genv_t / linger_n
                    env = 10.0 ** (-3.0 * tt) * (genv_t / hin_n if genv_t < hin_n else 1.0) * gfade
                    rf = grate * 2.0 ** (sgn_shift / 12.0 * tt)
                    p1 = gphi * L; p2 = gphi + 0.5
                    if p2 >= 1.0:
                        p2 -= 1.0
                    w1 = 0.5 - 0.5 * np.cos(2 * np.pi * gphi); w2 = 1.0 - w1
                    j1 = int(p1); f1 = p1 - j1; j2 = int(p2 * L); f2 = p2 * L - j2
                    v1 = loop[j1] + (loop[j1 + 1 if j1 + 1 < L else j1] - loop[j1]) * f1
                    v2 = loop[j2] + (loop[j2 + 1 if j2 + 1 < L else j2] - loop[j2]) * f2
                    g = gnorm * env * dimfloor[k]
                    GH[k, i] = g * (w1 * v1 + w2 * v2); GL[k, i] = g
                    gphi += rf / L
                    if gphi >= 1.0:
                        gphi -= 1.0
                    genv_t += 1
                    if tt > 1.67:
                        have = False
    return OUT, GH, DL, GL



def pass1_bands(x, edges, sr=SR):
    K = len(edges) + 1; Bk = np.empty((K, len(x))); prev = np.zeros(len(x))
    for k in range(K - 1):
        lp = signal.sosfilt(B._bw2(edges[k], 'low', sr), x); Bk[k] = lp - prev; prev = lp
    Bk[K - 1] = x - prev
    return Bk


def pass2(y, rg, edges, sr=SR):
    K = len(edges) + 1; z = np.zeros(len(y)); prev = np.zeros(len(y))
    for k in range(K - 2, -1, -1):
        hp = signal.sosfilt(B._bw2(edges[k], 'high', sr), y); z += rg[k + 1] * (hp - prev); prev = hp
    return z + rg[0] * (y - prev)


def itab(P, K, tear, n=257):
    """White hole: I_k(u) = integral from 0 to u of (1 - rho_k(shape(u'))) du', u = time to the onset / fall time."""
    r = B.shape_table(P['plunge'], n); w = (1 - r) ** P['bend']
    sg = (1 if P['blue'] else -1) * P['shift']
    rho = 2.0 ** ((sg * w[None, :] + tear[:, None] * w[None, :] / 100.0) / 12.0)
    f = 1 - rho
    return np.concatenate([np.zeros((K, 1)), np.cumsum((f[:, 1:] + f[:, :-1]) / 2, axis=1) / (n - 1)], axis=1)


@njit(cache=True)
def white_ctl(ON, hold_n, Tn, tab, p, d, c_open, c_close):
    """White hole. ON [K, n] onset flags from the usual detector. Returns the gains, the radii and u (time to the next
    onset / swell time; 2 when no swell runs). The audio is this many samples late in the engine; here it is offline."""
    K, n = ON.shape; nt = len(tab) - 1
    G = np.empty((K, n)); R = np.empty((K, n)); U = np.full((K, n), 2.0)
    for k in range(K):
        nxt = -1; last = -(1 << 40)
        # walk backwards once to know the next onset of every sample
        NX = np.empty(n, np.int64)
        for i in range(n - 1, -1, -1):
            if ON[k, i] != 0:
                nxt = i
            NX[i] = nxt
        gs = d
        for i in range(n):
            if ON[k, i] != 0:
                last = i
            r = 0.0
            nx = NX[i] if ON[k, i] == 0 else (NX[i + 1] if i + 1 < n else -1)
            if nx >= 0:
                u = (nx - i) / Tn[k]
                if u < 1.0:
                    x = u * nt; j = int(x); r = tab[j] + (tab[j + 1] - tab[j]) * (x - j)
                    U[k, i] = u
            if i - last <= hold_n[k]:
                r = 1.0; U[k, i] = 2.0
            g = d + (1.0 - d) * r ** p
            gs += (g - gs) * (c_open if g > gs else c_close[k])
            G[k, i] = gs; R[k, i] = r
    return G, R, U


def _setup(P, K, fc, sr, c=C2):
    sg = (1.0 if P['blue'] else -1.0) * P['shift']
    tear = (P['tear'] / 100.0) * c['tear_cents'] * np.where(np.arange(K) % 2 == 0, 1.0, -1.0)
    smear = (P['smear'] / 100.0) ** 2 * c['smear_max'] * sr * smear_hash(K)
    dcap = c['cap_lo'] * (c['cap_hi'] / c['cap_lo']) ** (P['dilate'] / 100.0) * sr
    per = sr / fc
    Wn = np.maximum(1, np.round(c['splice_s'] * sr / per)) * per
    xfn = np.minimum(c['splice_xf'] * sr, Wn / 2)
    Ln = (2 * np.maximum(1, np.round(c['grain_s'] * sr / per / 2)) * per).round().astype(np.int64)
    h = 10 ** (P['hang'] / 20) if P['hang'] > -90 else 0.0
    return sg, tear, smear, dcap, Wn, xfn, Ln, h


def fall(x, P, G, R, ON, edges, fc, sr=SR, c=C2, white=None, OX=None):
    """Runs the fall bank on x. Returns (delayed raw bands [K, n], ghost [n], extra; extra['GHK'] = the ghost per band)."""
    K = len(fc)
    sg, tear, smear, dcap, Wn, xfn, Ln, h = _setup(P, K, fc, sr, c)
    Bk = pass1_bands(x, edges, sr)
    dimfloor = dim_gain(np.full((K, 1), r_end(P)), fc, P, c)[:, 0]
    if white is None:
        U = np.zeros((1, 1)); Tw = np.zeros(K); IT = np.zeros((K, 2)); wf = False
    else:
        U, Tw = white; IT = itab(P, K, tear); wf = True
    OUT, GH, DL, GL = fall_bank(Bk, np.ascontiguousarray(R), np.ascontiguousarray(ON).astype(np.uint8), np.ascontiguousarray(G), sg,
                                float(P['bend']), tear, smear, dcap, Wn, xfn, c['trig_in'] * sr, c['trig_out'] * sr,
                                B.clamp3(*B.C['close'], fc) * sr, sr / fc, c['blue_guard'] * sr, wf, U, Tw, IT, h, P['linger'] * sr, Ln,
                                int(c['grain_wait'] * sr), c['hang_in'] * sr, int(c['hang_swap'] * sr),
                                10 ** (c['hang_boost_db'] / 20), 10 ** (c['hang_gate_db'] / 20), dimfloor,
                                np.zeros((K, len(x))) if OX is None else np.ascontiguousarray(OX), r_end(P) + 1e-9)
    return OUT, GH.sum(axis=0), dict(D=DL, GL=GL, Bk=Bk, Wn=Wn, Ln=Ln, GHK=GH)


def live2(x, P, sr=SR, c=C2, want=False):
    """Live with the fall bank: detector -> control law -> pass 1 -> per-band falling heads -> gains -> pass 2 (+ ghost)."""
    P = {**B.DEFAULTS, **D2, **P}
    K = int(np.clip(P['grain'], 8, B.C['live_max']))
    edges = B.live_edges(K); fc = B.band_centres(edges, sr)
    det = np.abs(B.lr4_split(x, edges, sr))
    G, R, ON = B.run_ctl(det, float(sr), fc, P, pw=0.5)      # the smoother runs on q = sqrt(gain), as the engine does
    white = None; lat = 0
    if P['pol'] == 'White':
        d, hold_s, tf = B.mass_terms(P)
        pos = np.arange(K) / max(1, K - 1)
        T = np.maximum(P['hor'] / 1000.0 * B.tidal(P, pos) * tf, 1.0 / sr)
        la = min(float(T.max()), c['white_la']); Tw = np.minimum(T, la) * sr
        if P['trig'] == 'Grid':
            la = 0.0
        G, R, U = white_ctl(ON, np.full(K, hold_s * sr), Tw, B.shape_table(P['plunge']), B.edge_power(P['edge']), d,
                            B._coef(B.C['open_s'], sr), B._coef(B.clamp3(*B.C['close'], fc), sr))
        white = (U, Tw); lat = int(round(la * sr))
    R = r_eff(R, P)
    Bd, GH, ex = fall(x, P, G, R, ON, edges, fc, sr, c, white)
    rg = np.sqrt(G * dim_s(R, fc, P, sr, c))
    y = pass2(np.sum(rg * Bd, axis=0), rg, edges, sr) + GH
    return (y, dict(G=G, R=R, ON=ON, fc=fc, edges=edges, ghost=GH, lat=lat, **ex)) if want else y


def _stft(x, N, H):
    win = signal.get_window('hann', N, fftbins=True)
    pad = np.concatenate([np.zeros(N), x, np.zeros(2 * N)])
    nf = (len(pad) - N) // H + 1
    idx = np.arange(N)[None, :] + H * np.arange(nf)[:, None]
    return np.fft.rfft(pad[idx] * win, axis=1), win, idx, len(pad)


def _deep_ctl(x, X, win, P, N, H, sr, look=0.25):
    """The control part of bhcore.deep: group gains and radii per frame, plus the Live detector's results."""
    NH = N // 2 + 1; nf = X.shape[0]
    start = B.deep_bands(int(P['grain']), N, sr); stop = np.concatenate([start[1:], [NH]])
    cs = np.concatenate([np.zeros((nf, 1)), np.cumsum(np.abs(X) ** 2, axis=1)], axis=1)
    E = np.sqrt(4 * (cs[:, stop] - cs[:, start]).T / (N * np.sum(win ** 2)))
    fc = np.maximum((start + stop) / 2 * sr / N, 20.0)
    KL = int(np.clip(P['grain'], 8, B.C['live_max'])); edges = B.live_edges(KL); fcl = B.band_centres(edges, sr)
    GL_, RL, ONL = B.run_ctl(np.abs(B.lr4_split(x, edges, sr)), float(sr), fcl, P, pw=0.25)
    centre = (np.arange(nf) * H - N + N // 2)
    last = np.clip(centre + int(look * N), -1, len(x) - 1)
    cum = np.concatenate([np.zeros((KL, 1), np.int64), np.cumsum(ONL != 0, axis=1)], axis=1)
    tl = (np.diff(cum[:, last + 1], axis=1, prepend=0) > 0)
    ticks = tl[np.searchsorted(edges, fc)].astype(np.uint8)
    G, R, ON = B.run_ctl(E, sr / H, fc, P, ticks=ticks, use_on=False, pw=0.5)
    return G, R, start, stop, fc, (GL_, RL, ONL, edges, fcl)


def deep2(x, P, sr=SR, N=1024, OS=4, c=C2, want=False, front='two'):
    """Deep with way B: the fall bank in front of the STFT (the detector still listens to the untouched input)."""
    P = {**B.DEFAULTS, **D2, **P}
    H = N // OS
    X0, win, idx, lp = _stft(x, N, H)
    _, _, _, _, _, (GLv, RL, ONL, edges, fcl) = _deep_ctl(x, X0, win, P, N, H, sr)
    RL = r_eff(RL, P)
    Bd, GH, ex = fall(x, P, GLv, RL, ONL, edges, fcl, sr, c)
    if front == 'two':                       # decided: the whole Live path with root gains, then root gains in the STFT
        rg = (GLv * dim_s(RL, fcl, P, sr, c)) ** 0.25
        xa = pass2(np.sum(rg * Bd, axis=0), rg, edges, sr)
    else:                                    # compared: pass 1 only, with root gains
        xa = np.sum(np.sqrt(GLv * dim_s(RL, fcl, P, sr, c)) * Bd, axis=0)
    X, win, idx, lp = _stft(xa, N, H)
    G, R, start, stop, fc, _ = _deep_ctl(x, X0, win, P, N, H, sr)
    R = r_eff(R, P)
    gb = np.repeat(np.sqrt(G * dim_s(R, fc, P, sr / H, c)), stop - start, axis=0).T
    y = np.zeros(lp); np.add.at(y, idx, np.fft.irfft(X * gb, n=N, axis=1) * win)
    y = y[N:N + len(x)] / (np.sum(win ** 2) / H) + GH
    return (y, dict(G=G, R=R, fc=fc, ghost=GH, **ex)) if want else y


def deepA(x, P, sr=SR, N=1024, OS=4, c=C2):
    """Way A, for the comparison only: a phase-vocoder shift per bin inside the STFT (ratio from the group's radius).
    Bins whose ratio is 1 pass untouched and re-seed the phase, so attacks stay exact."""
    P = {**B.DEFAULTS, **D2, **P}
    H = N // OS; NH = N // 2 + 1
    X, win, idx, lp = _stft(x, N, H)
    G, R, start, stop, fc, _ = _deep_ctl(x, X, win, P, N, H, sr)
    gb = np.repeat(G * dim_gain(R, fc, P, c), stop - start, axis=0).T
    sg = (1.0 if P['blue'] else -1.0) * P['shift']
    rho = np.repeat(2.0 ** (sg * (1 - R) ** P['bend'] / 12.0), stop - start, axis=0).T      # [nf, NH]
    Xg = X * gb; nf = X.shape[0]
    Y = np.zeros_like(Xg); b = np.arange(NH); om = 2 * np.pi * b * H / N
    acc = np.angle(Xg[0]); prev = np.angle(Xg[0])
    for m in range(nf):
        ph = np.angle(Xg[m]); mag = np.abs(Xg[m])
        dphi = ph - prev - om; dphi -= 2 * np.pi * np.round(dphi / (2 * np.pi)); prev = ph
        fb = b + dphi * N / (2 * np.pi * H)
        keep = np.abs(rho[m] - 1) < 1e-6
        Y[m, keep] = Xg[m, keep]
        mv = ~keep
        if mv.any():
            tb = np.round(b[mv] * rho[m, mv]).astype(np.int64).clip(0, NH - 1)
            tm = np.zeros(NH); tf = np.zeros(NH); best = np.zeros(NH)
            np.add.at(tm, tb, mag[mv])
            for s, t_, f_, m_ in zip(b[mv], tb, fb[mv] * rho[m, mv], mag[mv]):
                if m_ >= best[t_]:
                    best[t_] = m_; tf[t_] = f_
            hit = tm > 0
            acc[hit] += 2 * np.pi * H / N * tf[hit]
            Y[m, hit] += tm[hit] * np.exp(1j * acc[hit])
        acc[keep] = ph[keep]
    y = np.zeros(lp); np.add.at(y, idx, np.fft.irfft(Y, n=N, axis=1) * win)
    return y[N:N + len(x)] / (np.sum(win ** 2) / H)
