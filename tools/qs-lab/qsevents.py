# Task QS1 run 3: the Events (Tidal disruption, Flare, Jet, Evaporation), the Fates Orbit and Flyby as pitch, level and place
# laws, Matter (a plain oscillator to throw into the hole) and Real scale. Reference code for docs/quasar-dsp.md sections 8 to 12.
# event() is written per sample with an 8-frame control grid, in the order of quasar.cpp's eventLayer().
import numpy as np
from numba import njit
import qscore as Q
import qsgas as G
from qsgas import _bp_set, _norm

SR = 44100
TAU = 2 * np.pi
EV = dict(Tidal=1, Flare=2, Jet=3, Evaporation=4)
K_TIDAL = 171.0          # Spiral time / time of the peak: puts the t^(-5/3) tail at -60 dB exactly at the end
FLARE_TURNS = 5.0        # how often the flare is seen to circle before it falls in [tuned]
JET_RISE = 0.3           # the beam reaches 63 % of its final rapidity after this part of the length [tuned]


def s_tilt(tilt_deg):    # the same viewing factor as the Disk's hot spots (floor 0.3)
    return min(1.0, np.sqrt(np.sin(np.radians(tilt_deg)) ** 2 + 0.09))


# ---------------------------------------------------------------- the laws, as plain functions (used by the measurements)
def tidal_level(t, T):                      # brightness of the fall-back glow: fast rise, peak 1 at T / 171, then t^(-5/3)
    tau = np.maximum(1e-9, np.asarray(t, float) * K_TIDAL / T)
    return tau ** (-5.0 / 3.0) * np.exp((5.0 / 3.0) * (1.0 - 1.0 / tau))


def tidal_pitch(level):                     # a glowing body: brightness ~ temperature^4, colour ~ temperature
    return np.maximum(level, 1e-3) ** 0.25


def evap_octaves(t, T, S, curve=0.0):       # octaves below the note: temperature ~ 1 / mass, mass ~ (time left)^(1/3)
    x = np.asarray(t, float) / T
    u = 1.0 + (T - np.asarray(t, float)) * (2.0 ** (3.0 * S) - 1.0) / T
    o = np.log2(np.maximum(u, 1.0)) / 3.0
    return o + curve * (S * (1.0 - x) - o)


def jet_doppler(x, S, tilt_deg):            # the beam's and the counter beam's Doppler factors at x = t / T
    w = S * np.log(2.0) * (1.0 - np.exp(-np.asarray(x, float) / JET_RISE)); c = np.cos(np.radians(tilt_deg))
    return 1.0 / (np.cosh(w) - np.sinh(w) * c), 1.0 / (np.cosh(w) + np.sinh(w) * c)


def jet_dmax(S, tilt_deg):                  # the largest factor the beam reaches on its way
    c = np.cos(np.radians(tilt_deg)); we = S * np.log(2.0)
    if c < np.tanh(we):
        return 1.0 / max(1e-6, np.sqrt(1.0 - c * c))
    return 1.0 / (np.cosh(we) - np.sinh(we) * c)


def flyby_laws(t, Tf, shift=7.0, bend=1.5, dopp=30.0, dim=50.0, width=100.0, direction=1.0):
    """A parabolic pass (Barker's equation, closed form). Returns pitch factor, level factor, pan, and D = tan(half the angle)."""
    We = 12.0 / np.sqrt(bend / 1.5)
    W = We * (2.0 * np.asarray(t, float) / Tf - 1.0)
    y = np.cbrt(1.5 * W + np.sqrt(2.25 * W * W + 1.0)); D = y - 1.0 / y
    ye = np.cbrt(1.5 * We + np.sqrt(2.25 * We * We + 1.0)); Le = 1.0 / (1.0 + (ye - 1.0 / ye) ** 2)
    L = (1.0 / (1.0 + D * D) - Le) / (1.0 - Le)               # r_closest / r, taken to exactly 0 at both ends (so the note starts in tune)
    k = 1.0 - 2.0 ** (-min(shift, 12.0) / 12.0)               # r_s / r_closest: at most 1/2 (one octave), closer is a capture
    b = dopp / 100.0 * 0.5 * np.sqrt(k)                       # speed along the line of sight at its largest, in units of c
    pitch = (1.0 - k * L) / (1.0 + b * 2.0 * D * L)           # the slowed clock (exact for a fall from far away) and the Doppler shift
    level = 1.0 - 0.8 * dim / 100.0 * L
    pan = direction * D / np.sqrt(1.0 + D * D) * min(1.0, width / 100.0)
    return pitch, level, pan, D


def orbit_laws(n, sr, period, dopp=30.0, tilt=30.0, width=100.0, insp=0.0, t_fall=None, fall_s=0.225, direction=1.0):
    """Fate Orbit: a steady circle while held; from t_fall on the period shrinks by the inspiral law during the fall."""
    t = np.arange(n) / sr
    y = np.zeros(n) if t_fall is None else np.clip((t - t_fall) / fall_s, 0.0, 1.0)
    P = period * np.maximum(1.0 - insp / 100.0 * y, 1e-9) ** 0.375
    P = np.maximum(P, 0.025)                                  # at most 40 turns a second, as the effect's Spin
    th = direction * TAU * np.cumsum(1.0 / (P * sr))
    b = np.minimum(0.6, 0.5 * dopp / 100.0 * s_tilt(tilt) * (period / P) ** (1.0 / 3.0))
    c = np.cos(th); tune = 0.5 * (1.0 + np.sqrt(1.0 - b * b))
    return tune / (1.0 - b * c), ((1.0 - b) / (1.0 - b * c)) ** 2, np.sin(th) * min(1.0, width / 100.0), th


# ---------------------------------------------------------------- the four events, per sample
@njit(cache=True)
def _saw(ph, dt):                           # a saw with the corner rounded over one sample (polyBLEP)
    v = 2.0 * ph - 1.0
    if ph < dt:
        x = ph / dt; v -= x + x - x * x - 1.0
    elif ph > 1.0 - dt:
        x = (ph - 1.0) / dt; v -= x * x + x + x + 1.0
    return v


@njit(cache=True)
def _top(f, sr):
    return min(1.0, max(0.0, (0.45 * sr - f) / (0.08 * sr)))


@njit(cache=True)
def _event(ev, n, sr, fN, T, S, curve, tilt, sfl, seed, ktid, turns, jrise):
    M = np.zeros(n); Sd = np.zeros(n); ENV = np.zeros(n); FQ = np.zeros(n); AUX = np.zeros(n)
    rs = seed; rs2 = seed * 7 + 11
    ph = 0.0; ph2 = 0.0; ph3 = 0.0; orb = 0.0
    A = 0.0; At = 0.0; Ad = 0.0; f = fN; f2 = fN
    zr = 1.0; zi = 0.0; cr = 1.0; ci = 0.0; b = 0.0; mean = 0.0; sc = 1.0; beam = 1.0; pan = 0.0
    g1 = 1.0; g2 = 0.0
    a1 = a2 = a3 = 0.0; kk = 1.0; i1 = i2 = 0.0; nrm = 0.0            # the band that follows the pitch
    c1 = c2 = c3 = 0.0; ck = 1.0; j1 = j2 = 0.0; cn = 0.0              # the burst's fixed band (Tidal)
    ct = np.cos(tilt); st = np.sin(tilt); boost = 0.5 + ct
    tpk = T / ktid; bdec = min(0.060, max(0.003, 6.0 * tpk))
    if ev == 1:
        c1, c2, c3, ck = _bp_set(min(4.0 * fN, 0.45 * sr), 1.5, sr); cn = _norm(min(4.0 * fN, 0.45 * sr), 1.5, sr)
    we = S * np.log(2.0); dmax = 1.0
    if ev == 3:
        if ct < np.tanh(we):
            dmax = 1.0 / max(1e-6, np.sqrt(1.0 - ct * ct))
        else:
            dmax = 1.0 / (np.cosh(we) - np.sinh(we) * ct)
    cturn = turns / T * S * np.log(2.0) / (1.0 - 2.0 ** (-S))
    tauE = T / (2.0 ** (3.0 * S) - 1.0)
    fin_n = 0.003 * sr
    for i in range(n):
        t = i / sr; x = t / T
        if i % 8 == 0:
            a = 0.0
            if ev == 1:                                              # Tidal disruption
                tau = max(1e-6, t / tpk)
                a = tau ** (-5.0 / 3.0) * np.exp((5.0 / 3.0) * (1.0 - 1.0 / tau)) if x < 1.05 else 0.0
                f = fN * max(a, 1e-3) ** 0.25
                a1, a2, a3, kk = _bp_set(f, 8.0, sr); nrm = _norm(f, 8.0, sr)
            elif ev == 2:                                            # Flare
                o = S * (1.0 - min(1.0, x))
                r = min(1.0, max(0.0, x / 0.15)); a = r * r * (3.0 - 2.0 * r) * (0.4 + 0.6 * x) if x < 1.0 else 0.0
                f = fN * 2.0 ** (-o)
                b = min(0.6, 0.408248 * 2.0 ** (-o / 3.0) * sfl)
                orb += TAU * cturn * 2.0 ** (-o) * 8.0 / sr
                if orb > TAU:
                    orb -= TAU
                cs = np.cos(orb); tune = 0.5 * (1.0 + np.sqrt(1.0 - b * b))
                f2 = min(0.45 * sr, f * tune / (1.0 - b * cs))
                bm = (1.0 - b) / (1.0 - b * cs); beam = bm * bm; pan = np.sin(orb)
                mean = (1.0 - b) ** 4 * (1.0 + 1.5 * b * b) / (1.0 - b * b) ** 3.5
                sc = 2.0 / (1.0 - ((1.0 - b) / (1.0 + b)) ** 4)
                mm = 1.0 / max(1e-9, np.sqrt(zr * zr + zi * zi)); zr *= mm; zi *= mm
                cr = np.cos(TAU * f2 / sr); ci = np.sin(TAU * f2 / sr)
                a1, a2, a3, kk = _bp_set(f, 6.0, sr); nrm = _norm(f, 6.0, sr)
                AUX[i] = orb
            elif ev == 3:                                            # Jet
                w = we * (1.0 - np.exp(-x / jrise)); ch = np.cosh(w); sh = np.sinh(w)
                d1 = 1.0 / (ch - sh * ct); d2 = 1.0 / (ch + sh * ct)
                a = np.exp(-4.0 * x) if x < 1.5 else 0.0
                f = min(0.45 * sr, fN * d1); f2 = fN * d2
                g1 = d1 / dmax; g2 = d2 / dmax
                fc = min(2.0 * f, 0.45 * sr); a1, a2, a3, kk = _bp_set(fc, 2.0, sr); nrm = _norm(fc, 2.0, sr)
                AUX[i] = f2
            elif ev == 4:                                            # Evaporation
                u = 1.0 + max(0.0, T - t) / tauE; o = np.log2(u) / 3.0
                o += curve * (S * (1.0 - min(1.0, x)) - o)
                f = min(0.45 * sr, fN * 2.0 ** (-o)); a = 2.0 ** (-2.0 * o) if x < 1.0 else 0.0
                fc = min(1.5 * f, 0.45 * sr); a1, a2, a3, kk = _bp_set(fc, 3.0, sr); nrm = _norm(fc, 3.0, sr)
            At = a; Ad = (a - A) / 8.0
        else:
            AUX[i] = AUX[i - 1]
        A += Ad
        if (Ad < 0 and A < At) or (Ad > 0 and A > At):
            A = At
        fin = 0.5 - 0.5 * np.cos(np.pi * i / fin_n) if i < fin_n else 1.0
        rs = (rs * 1664525 + 1013904223) & 0xFFFFFFFF; nz = rs / 2147483648.0 - 1.0
        v3 = nz - i2; v1 = a1 * i1 + a2 * v3; v2 = i2 + a2 * i1 + a3 * v3; i1 = 2 * v1 - i1; i2 = 2 * v2 - i2
        band = v1 * kk * nrm
        mid = 0.0; side = 0.0; env = A * fin
        if ev == 1:
            burst = 0.0
            if t < 8.0 * bdec:
                v3 = nz - j2; v1 = c1 * j1 + c2 * v3; v2 = j2 + c2 * j1 + c3 * v3; j1 = 2 * v1 - j1; j2 = 2 * v2 - j2
                burst = v1 * ck * cn * np.exp(-t / bdec) * fin
            mid = 0.8 * burst + A * fin * (0.6 * np.sin(TAU * ph) * _top(f, sr) + 0.4 * band)
            side = 0.3 * burst * np.sin(TAU * 0.37 * t)
            ph += f / sr
        elif ev == 2:
            r = zr * cr - zi * ci; im = zr * ci + zi * cr; zr = r; zi = im
            u = (1.0 - b) / (1.0 - b * r); u = u * u; u = u * u
            wv = (u - mean) * sc * _top(2.0 * f2, sr) + (1.0 - _top(2.0 * f2, sr)) * r
            e = min(1.0, max(0.0, (T - t) / 0.015)); e = 0.5 - 0.5 * np.cos(np.pi * e)
            mid = A * fin * e * beam * (0.5 * wv + 0.3 * band); side = mid * pan
            env = A * fin * e
        elif ev == 3:
            dt = min(0.45, f / sr)
            sL = _saw(ph, min(0.45, dt * 1.005)); sR = _saw(ph2, min(0.45, dt / 1.005)); sC = _saw(ph3, min(0.45, f2 / sr))
            tp = _top(f * 1.005, sr)
            jet = 0.5 * (sL + sR) * tp * g1; cj = sC * g2
            mid = A * fin * (0.35 * (jet + cj) * (0.7 + 0.3 * boost) + 0.5 * boost * g1 * band)
            side = A * fin * 0.35 * (0.5 * (sL - sR) * tp * g1 + 0.7 * st * (jet - cj))
            ph += f * 1.005 / sr; ph2 += f / 1.005 / sr; ph3 += f2 / sr
            if ph2 >= 1.0:
                ph2 -= 1.0
            if ph3 >= 1.0:
                ph3 -= 1.0
        elif ev == 4:
            e = min(1.0, max(0.0, (T - t) / 0.003)); e = 0.5 - 0.5 * np.cos(np.pi * e)
            mid = A * fin * e * (0.5 * np.sin(TAU * ph) * _top(f, sr) + 0.5 * (0.3 + 0.7 * min(1.0, x)) * band)
            if t >= T and t < T + 0.08:                               # the last flash: everything at once, gone in 30 ms
                u = t - T; fl = min(1.0, u / 0.0005) * np.exp(-u / 0.008)
                rs2 = (rs2 * 1664525 + 1013904223) & 0xFFFFFFFF; nz2 = rs2 / 2147483648.0 - 1.0
                mid += 0.7 * fl * nz; side += 0.3 * fl * nz2
            env = A * fin * e
            ph += f / sr
        if ph >= 1.0:
            ph -= 1.0
        M[i] = 0.5 * mid; Sd[i] = 0.5 * side; ENV[i] = env; FQ[i] = f
    return M, Sd, ENV, FQ, AUX


def event(name, f_note, P=None, sr=SR, seed=4242, ring=True, want=False):
    """One Event. P: btime (the length), bstart (how far the pitch travels), bcurve, btilt, and the Ring's ids.
    Flare ends in the hole (the ring is struck at the end), Tidal disruption strikes it at once; Evaporation leaves no hole: no ring."""
    q = dict(Q.DEFAULTS); q.update(P or {})
    T = float(q['btime']); ev = EV[name]
    tail = {1: 0.06 * T + 0.02, 2: 0.02, 3: 0.5 * T + 0.02, 4: 0.1}[ev]
    n = int((T + tail) * sr)
    M, S, ENV, FQ, AUX = _event(ev, n, float(sr), float(f_note), T, float(q['bstart']), q['bcurve'] / 100.0, np.radians(q['btilt']),
                                float(s_tilt(q['btilt'])), seed, K_TIDAL, FLARE_TURNS, JET_RISE)
    y = np.stack([M + S, M - S], axis=1)
    if ring and ev in (1, 2) and Q.db(q.get('rng', -6.0)) > 0:
        r = Q.voice(f_note, q, fate='Ring', sr=sr)
        at = 0 if ev == 1 else int(T * sr)
        out = np.zeros((max(len(y), at + len(r)), 2)); out[:len(y)] += y; out[at:at + len(r)] += r; y = out
    return (y, dict(env=ENV, f=FQ, aux=AUX)) if want else y


# ---------------------------------------------------------------- Matter: a plain bright oscillator with a moving pitch
def matter(f, sr=SR, bright=0.6, sub=0.0, level=0.5):
    """f: the pitch per sample (an array). A band-limited saw-like tone (the app's tables are QS2's; this stands in for them)."""
    f = np.asarray(f, float); ph = TAU * np.cumsum(f) / sr; y = np.zeros(len(f))
    for h in range(1, 40):
        g = np.clip((0.45 * sr - h * f) / (0.05 * sr), 0.0, 1.0)
        if not g.any():
            break
        y += g * np.sin(h * ph) / h ** (2.0 - bright)
    return level * (y / 1.6 + sub * np.sin(0.5 * ph))


def place(x, pan, level=None):              # mono into stereo at pan (-1..1), equal power
    a = (np.asarray(pan) + 1.0) * np.pi / 4
    y = np.stack([x * np.cos(a), x * np.sin(a)], axis=1) * np.sqrt(2.0)
    return y if level is None else y * np.asarray(level)[:, None]


# ---------------------------------------------------------------- Real scale
HBAR, CL, GN, KB, MSUN = 1.054571817e-34, 2.99792458e8, 6.6743e-11, 1.380649e-23, 1.98847e30
F_UNIT = 1.0 / (TAU * Q.TSUN)               # c^3 / (2 pi G M_sun) = 32312 Hz
HAWKING_K = HBAR * CL ** 3 / (8 * np.pi * GN * MSUN * KB)          # 6.17e-8 K for one Sun
HAWKING_HZ = 2.821439 * KB * HAWKING_K / (TAU * HBAR)             # where that glow peaks: 3627 Hz for one Sun
EVAP_YEARS = 5120 * np.pi * GN ** 2 * MSUN ** 3 / (HBAR * CL ** 4) / 3.15576e7   # 2.1e67 years for one Sun


def fold(f_ref):                            # whole octaves that bring a real pitch into hearing; 0 when it already is
    if 30.0 <= f_ref <= 4000.0:
        return 0
    return int(np.ceil(np.log2(220.0 / f_ref)))            # into 220 .. 440 Hz


def real_scale(msun, ratio=0.8, spin=0.7, start=3.0):
    """Everything Real scale needs. Decided in run 3: msun is the mass of THE hole (the one that rings and carries the disk);
    the two holes before the merger weighed msun / final_mass(nu) together."""
    nu = Q.sym_ratio(ratio); mf = float(msun); msun = mf / Q.final_mass(nu)
    f_ref = F_UNIT / mf * Q.qnm_F('220', 0.7)             # the fold is taken at spin 0.7, so the spin knob never jumps an octave
    k = fold(f_ref)
    ring = F_UNIT / mf * Q.qnm_F('220', spin)
    kap = Q.kappa_fit(ratio); span = max(0.25, start + np.log2(kap)); mc = msun * nu ** 0.6
    t_real = Q.tau_to_merge(kap * ring * 2.0 ** (-span), mc) - Q.tau_to_merge(kap * ring, mc)
    isco = G.isco_hz(mf, spin)
    return dict(msun=mf, mass_before_merger=msun, octaves=k, ring_hz=ring, ring_heard_hz=ring * 2.0 ** k,
                merge_hz=kap * ring, spiral_s=t_real, spiral_heard_s=t_real / 2.0 ** k,
                disk_inner_hz=isco, disk_inner_heard_hz=isco * 2.0 ** k,
                pair_hz=(1862.0 / mf, 2793.0 / mf), pair_heard_hz=(1862.0 / mf * 2.0 ** k, 2793.0 / mf * 2.0 ** k),
                hawking_hz=HAWKING_HZ / mf, hawking_heard_hz=HAWKING_HZ / mf * 2.0 ** k, hawking_k=HAWKING_K / mf,
                evaporation_years=EVAP_YEARS * mf ** 3, final_spin_of_ratio=float(Q.final_spin(nu)))
