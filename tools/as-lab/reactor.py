# task AS1 run 1: the Reactor of Proxima Centauri (type 'acen'): isotope synthesis, the reference code.
# Run 2 added: the Bend amplifier's pull (warp=) and Folds inside the emission, and max_n (mode Tick). The amplifiers: amps.py.
# docs/alpha-centauri-dsp.md section 1 describes exactly what this file does. numpy and scipy only.
#   reactor()     one voice's reactor at the oversampled rate (emissions, Charge, Half-life, Stability, Fission, Fusion)
#   voice()       reactor -> Element 115 -> down to the output rate -> Sub (still without the amplifiers: run 2)
#   pulse_note()  mode Pulse: one short, phase-locked hit      hover_line()  mode Hover: a sustained, gliding line
import numpy as np
from scipy import signal

SR = 44100
OS = 2                 # the engine's oversampling of the reactor and Element 115 (decided in run 1, see the alias table)
TSIZE = 2048           # isotope table length; mip level m holds harmonics 1..2^m
NBUF = 256             # points of the stored last emission (Fusion reads it; the display report shows it)
FREF = 65.406          # C2: Key follow 0 % holds the formant where it sits on this note
# constants tuned in run 1 (every one is in the doc)
TAPER = 0.10           # the last 10 % of a cycle (or of a Fission slot) fades the emission to zero
TAPER_MIN_S = 4.0 / 44100   # ... but never shorter than this
ATTACK_Q = 0.25        # the emission fades in over a quarter of the isotope's own period ...
ATTACK_MAX = 0.10      # ... at most 10 % of the slot
ATTACK_MIN_S = 2.0 / 44100
FUS_MAX = 1.00         # Fusion 100 % = the last emission pushes the read phase by up to one cycle (the amount is fus^1.5)
FUS_SMOOTH = 3         # the stored emission is smoothed over 3 points before it is used
P_MIN = 0.02           # Stability 0 %: 2 % of the cycles still fire (single random ticks)
P_EXP = 2.0
JIT = 0.30             # Stability 0 %: an emission starts up to 30 % of a cycle late
AMP_VAR = 0.60         # ... and is up to 60 % quieter
CH_VAR = 0.50          # ... and its Charge moves up to +-0.25 octave
E115_DB = 24.0         # Element 115 100 % = 24 dB into the saturator (gain in dB = 24 * e^2)
CRIT_DB = 6.0          # critical (150 %) adds 6 dB more
CRIT_HALF = 3.0        # critical: Half-life grows up to (1 + 3 * level) times
CRIT_FUS = 0.6         # critical: Fusion rises by up to 0.6 * sqrt(critical) * level of what is left to 100 %
DRIFT_OCT = 1.0        # Hover: Drift 100 % moves Charge +-1 octave
DRIFT_HZ = 0.8         # ... with a new target 0.8 times a second
DC_HZ = 12.0           # the DC blocker after Element 115
CH_TOP = 0.18          # the formant (Charge x pitch) never goes above 0.18 x the sample rate (7.9 kHz at 44.1 kHz)
# Bend (run 2, dsp doc 2.2)
BEND_FAR = 0.90        # Mass 100 %: far from the Lens point the wave runs at 10 % of its speed
BEND_W0, BEND_W1 = 0.25, 0.01   # the width of the pull (in cycles): 0.25 (1 - Mass)^2 + 0.01
FOLD_TOP = 0.25        # Folds are held so that pitch x Charge x pull speed x (1 + 1.5 Folds) stays under 0.25 x sr
FOLD_BW = 1.5          # each fold counts as 1.5 x more bandwidth when the mip level is chosen


CHEAP_TANH = False     # run 4: switches for measuring the engine's cheap forms against the exact ones (dsp doc 4.3)
WARP_TABLE = 0


def tanh_cheap(v):
    v = np.clip(v, -3.0, 3.0); return v * (27.0 + v * v) / (27.0 + 9.0 * v * v)


DEFAULTS = dict(iso='Core', ipos=0.0, charge=1.0, ctrack=1.0, half=1.0, stab=1.0, seed=115, fiss=1, fus=0.0, e115=0.5,
                sub=-90.0, suboct=-1, subiso=0, plock=1, cenv=3.0, ctime=50.0, len=90.0, aa=0.5, ar=4.0, drift=0.2,
                glide=0.0, level=-6.0)


def P_(**kw):
    p = dict(DEFAULTS); p.update(kw); return p


# ---------- the seeded pattern (Stability): the same four numbers in Python and in C++ ----------
def _mix(h):
    h &= 0xFFFFFFFF
    h ^= h >> 16; h = (h * 0x7FEB352D) & 0xFFFFFFFF
    h ^= h >> 15; h = (h * 0x846CA68B) & 0xFFFFFFFF
    h ^= h >> 16
    return h


def pattern(seed, key, n):
    """Four numbers in [0, 1) for emission n of a note on 'key' (MIDI number) with this Seed."""
    h = _mix(seed * 0x9E3779B1 + key * 0x85EBCA6B + n * 0xC2B2AE35 + 0x27D4EB2F)
    out = []
    for _ in range(4):
        out.append(h / 4294967296.0); h = _mix(h + 0x9E3779B9)
    return out


# ---------- isotopes: single cycles given as harmonic amplitudes, all in sine phase (every table starts at zero) ----------
def _harm(name, pos, K=TSIZE // 4):
    k = np.arange(1, K + 1, dtype=float); a = np.zeros(K)
    if name == 'Core':            # sine at 0 % to a full saw-like stack at 100 %
        a = k ** -(1.0 + 5.0 * (1 - pos) ** 2); a[1:] *= min(1.0, pos * 4)
    elif name == 'Hollow':        # odd harmonics only: hollow, square-like; Position brightens
        a = np.where(k % 2 == 1, k ** -(2.2 - 1.4 * pos), 0.0)
    elif name == 'Prime':         # harmonics on prime numbers: glassy, a little bell-like
        pr = [1, 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61]
        for i, q in enumerate(pr):
            a[q - 1] = (0.5 + 0.5 * (i % 2)) * q ** -(1.6 - 1.1 * pos)
    elif name == 'Shard':         # a formant bump that Position moves from the 3rd to the 12th harmonic: nasal to metallic
        c = 3 + 9 * pos; a = np.exp(-0.5 * ((k - c) / (0.8 + 0.25 * c)) ** 2) + 0.6 / k ** 2
    else:
        raise ValueError(name)
    return a


_cache = {}


def table_set(name, pos, sample=None):
    """Mip levels 0..9 of an isotope: level m = harmonics 1..2^m. 'sample' = a slice of a sample used as one cycle."""
    key = (name, round(pos, 4), None if sample is None else (len(sample), float(sample[:8].sum())))
    if key in _cache:
        return _cache[key]
    K = TSIZE // 4
    if sample is None:
        spec = np.zeros(TSIZE // 2 + 1, complex); spec[1:K + 1] = -1j * _harm(name, pos) * TSIZE / 2
    else:                         # a slice: fade its two ends over 1/16 so it closes into a cycle, resample to the table, drop DC
        s = np.array(sample, float); n = len(s); e = max(2, n // 16)
        w = np.ones(n); r = 0.5 - 0.5 * np.cos(np.pi * np.arange(e) / e); w[:e] = r; w[-e:] = r[::-1]
        s = signal.resample(s * w, TSIZE); spec = np.fft.rfft(s); spec[0] = 0; spec[K + 1:] = 0
    levels = []
    for m in range(10):
        sp = spec.copy(); sp[2 ** m + 1:] = 0
        levels.append(np.fft.irfft(sp, TSIZE))
    g = 1.0 / (np.max(np.abs(levels[-1])) + 1e-12)
    levels = [np.append(t * g, t[0] * g) for t in levels]     # one guard point for the linear read
    _cache[key] = levels
    return levels


def read(tab, th):
    x = (th - np.floor(th)) * TSIZE; i = x.astype(int); fr = x - i
    return tab[i] + (tab[i + 1] - tab[i]) * fr


def flight(n, rate_hz, fs, seed, key=0):
    """The slow random walk used for Hover's drift (and later for the Waves' 'Flight'): -1..1, smooth, seeded."""
    t = np.arange(n) / fs * rate_hz; i = t.astype(int); fr = t - i
    v = np.array([pattern(seed, key, 100000 + j)[0] * 2 - 1 for j in range(int(i.max()) + 3)])
    s = 0.5 - 0.5 * np.cos(np.pi * fr)
    return v[i] * (1 - s) + v[i + 1] * s


def bend_consts(m, lens, smax=1e9):
    """The pull curve's numbers: w(phi) = a phi + b wd (atan((phi - x0) / wd) + atan(x0 / wd)); peak speed a + b <= smax."""
    a = 1.0 - BEND_FAR * m; x0 = 0.05 + 0.90 * lens; wd = BEND_W0 * (1 - m) ** 2 + BEND_W1
    A = lambda w: np.arctan((1 - x0) / w) + np.arctan(x0 / w)
    if smax - a > 1e-6:
        for _ in range(3):                      # hold the peak speed: widen the pull
            wd = max(wd, (1 - a) / ((smax - a) * A(wd)))
    b = (1 - a) / (wd * A(wd))
    return a, b, wd, x0


def bend_warp(phi, m, lens, smax=1e9):
    if m <= 0:
        return phi, 1.0
    a, b, wd, x0 = bend_consts(m, lens, smax)
    if WARP_TABLE:                          # run 4, the cheap form: w on WARP_TABLE + 1 equal points per cycle, read in a straight line
        g = np.arange(WARP_TABLE + 1) / WARP_TABLE
        return np.interp(phi, g, a * g + b * wd * (np.arctan((g - x0) / wd) + np.arctan(x0 / wd))), a + b
    return a * phi + b * wd * (np.arctan((phi - x0) / wd) + np.arctan(x0 / wd)), a + b


def fold(y, folds):
    """Folds 0..8: the wave is pushed (1 + Folds) times through a sine fold; under 1 it fades in."""
    if isinstance(folds, (int, float)) and folds <= 0:
        return y
    return y + np.minimum(folds, 1.0) * (np.sin(0.5 * np.pi * (1.0 + folds) * y) - y)


def _v(P, name, i):
    """A setting may be one number or a curve (one value per oversampled sample): the lab's automation."""
    v = P[name]
    return float(v[min(i, len(v) - 1)]) if isinstance(v, np.ndarray) else v


# ---------- the reactor ----------
def reactor(P, f, lvl, key=36, sr=SR, os_=OS, phase0=0.0, t_note=None, sample=None, flags=None, warp=None, folds=0.0, max_n=None):
    """f: the pitch in Hz per oversampled sample. lvl: 0..1 per sample, the note's level (velocity x amp envelope),
    used only by 'critical'. t_note: seconds since the last note start per sample (drives the Charge sweep).
    Returns the emission train at sr * os_. flags (a list) collects which emissions fired."""
    fs = sr * os_; N = len(f); out = np.zeros(N)
    t = np.arange(N) / fs if t_note is None else t_note
    c = P['charge'] * 2.0 ** (P['cenv'] * np.exp(-3.0 * t / (P['ctime'] / 1000.0))) * (FREF / f) ** (1.0 - P['ctrack'])
    if P.get('drift', 0) > 0 and P.get('_hover'):
        c = c * 2.0 ** (DRIFT_OCT * P['drift'] * flight(N, DRIFT_HZ, fs, P['seed'], key))
    c = np.clip(c, 0.25, np.maximum(1.0, CH_TOP * sr / f))
    if P.get('_cstep'):                     # run 4, the cheap form: Charge worked out every '_cstep' samples, a straight line between
        ii = np.arange(N); c = np.interp(ii, ii[::P['_cstep']], c[::P['_cstep']])
    tabs = table_set('Core' if sample is not None else P['iso'], P['ipos'], sample)
    grid = np.arange(NBUF + 1) / NBUF; yprev = np.zeros(NBUF + 1)
    tpos = -phase0 * fs / f[0]; n = 0
    while True:
        ia = max(0, int(np.ceil(tpos)))
        if ia >= N or (max_n is not None and n >= max_n):
            break
        fa = f[ia] if ia == 0 or tpos <= 0 else f[ia - 1] + (f[ia] - f[ia - 1]) * (tpos - (ia - 1))   # the pitch at the exact start of the cycle
        T = fs / fa; ib = min(N, int(np.ceil(tpos + T)))
        idx = np.arange(ia, ib); phi = (idx - tpos) / T; phi_t = phi; speed = 1.0
        if warp is not None and _v(warp, 'm', ia) > 0:                                   # Bend: the cycle's time axis is pulled toward the Lens point
            phi, speed = bend_warp(phi_t, _v(warp, 'm', ia), _v(warp, 'lens', ia), max(1.0, CH_TOP * sr / (c[idx].max() * f[ia])))
        crit = float(np.clip((_v(P, 'e115', ia) - 1.0) / 0.5, 0, 1)); stab = _v(P, 'stab', ia); k = int(_v(P, 'fiss', ia))
        p_fire = stab ** P_EXP + P_MIN * (1 - stab); inst = 1.0 - stab
        u = pattern(P['seed'], key, n) if inst > 0 else (0.0, 0.0, 0.0, 0.5)
        fired = u[0] < p_fire
        if flags is not None:
            flags.append(bool(fired))
        if not fired:
            yprev = yprev * 0.5; tpos += T; n += 1; continue
        L = float(lvl[ia]); half = _v(P, 'half', ia) * (1 + CRIT_HALF * crit * L)
        fus = _v(P, 'fus', ia); fus = fus + (1 - fus) * CRIT_FUS * np.sqrt(crit) * L
        jit = JIT * inst * u[1]; amp = 1 - AMP_VAR * inst * u[2]; cc = c[idx] * 2.0 ** (CH_VAR * inst * (u[3] - 0.5))
        phe = phi - jit; on = phe >= 0; phe = np.maximum(phe, 0)
        j = np.minimum(np.floor(phe * k), k - 1); phl = phe - j / k                      # the Fission slot and the place in it
        C = np.cumsum(cc * np.diff(phi, prepend=phi[0] - 1.0 / T))
        first = np.ones(len(idx), bool); first[1:] = j[1:] != j[:-1]
        fi = np.maximum.accumulate(np.where(first, np.arange(len(idx)), 0))
        th = C - (C - cc * phl)[fi]                                                      # the read phase restarts in every slot
        if fus > 0:
            th = th + FUS_MAX * fus ** 1.5 * np.interp(phi, grid, yprev)
        f_now = f[ia]
        te = max(TAPER, TAPER_MIN_S * f_now)                                             # fade to zero at the cycle's end
        env = 2.0 ** (-phe / half) * np.where(phi > 1 - te, 0.5 + 0.5 * np.cos(np.pi * (phi - (1 - te)) / te), 1.0)
        if k > 1:                                                                        # and at the end of each slot
            ts = max(TAPER, TAPER_MIN_S * f_now * k); x = phl * k
            env = env * np.where(x > 1 - ts, 0.5 + 0.5 * np.cos(np.pi * np.minimum(x - (1 - ts), ts) / ts), 1.0)
        a = np.maximum(np.minimum(ATTACK_Q / cc, ATTACK_MAX / k), ATTACK_MIN_S * f_now)  # fade in
        env = env * (0.5 - 0.5 * np.cos(np.pi * np.minimum(phl / a, 1.0)))
        fo = _v({'f': folds}, 'f', ia)
        fo = min(fo, max(0.0, (FOLD_TOP * sr / (cc.max() * f_now * speed) - 1.0) / FOLD_BW))
        if speed != 1.0:                                                                 # the fades also run in real time, so a hard pull cannot click
            env = env * (0.5 - 0.5 * np.cos(np.pi * np.minimum(phi_t / (ATTACK_MIN_S * f_now), 1.0)))
            tt = TAPER_MIN_S * f_now; env = env * np.where(phi_t > 1 - tt, 0.5 + 0.5 * np.cos(np.pi * np.minimum(phi_t - (1 - tt), tt) / tt), 1.0)
        m = 9 if P.get('_nomip') else int(np.clip(np.floor(np.log2(max(1.0, 0.5 * sr / (cc.max() * f_now * speed * (1 + FOLD_BW * fo))))), 0, 9))
        y = amp * read(tabs[m], th) * env * on
        out[idx] = fold(y, fo) if fo > 0 else y
        yb = np.interp(grid, phi, y, left=0.0, right=0.0)
        yprev = np.convolve(np.pad(yb, 1, mode='edge'), np.ones(FUS_SMOOTH) / FUS_SMOOTH, mode='valid')
        tpos += T; n += 1
    return out


def saturate(x, e115, lvl=None):
    e115 = e115[:len(x)] if isinstance(e115, np.ndarray) else e115
    crit = np.clip((e115 - 1.0) / 0.5, 0, 1); e = np.minimum(e115, 1.0)
    g = 10 ** ((E115_DB * e * e + CRIT_DB * crit * (lvl if lvl is not None else 1.0)) / 20.0)
    if CHEAP_TANH:                          # run 4, the cheap form (dsp doc 4.3)
        return tanh_cheap(g * x) / tanh_cheap(g)
    return np.tanh(g * x) / np.tanh(g)


def down(x, os_):
    return x if os_ == 1 else signal.resample_poly(x, 1, os_)


def dc_block(y, sr=SR):
    """One-pole high pass at DC_HZ after Element 115 (an emission is not symmetric, so it carries a little DC). State 0 at the note start."""
    r = np.exp(-2 * np.pi * DC_HZ / sr)
    return signal.lfilter([1, -1], [1, -r], y)


def voice(P, f, lvl, key=36, sr=SR, os_=OS, phase0=0.0, t_note=None, sample=None, sub_phase=None):
    """Reactor -> Element 115 (both oversampled) -> output rate -> + Sub. f, lvl, t_note at the oversampled rate."""
    x = reactor(P, f, lvl, key, sr, os_, phase0, t_note, sample)
    y = dc_block(down(saturate(x, P['e115'], lvl), os_), sr)
    if P['sub'] > -90:
        fo = f[::os_][:len(y)] * 2.0 ** P['suboct']
        ph = np.cumsum(fo) / sr - fo[0] / sr if sub_phase is None else sub_phase
        s = read(table_set(P['iso'], P['ipos'], sample)[3], ph) if P['subiso'] else np.sin(2 * np.pi * ph)
        y = y + 10 ** (P['sub'] / 20.0) * s
    return y


def key_hz(key, tune=0.0):
    return 440.0 * 2.0 ** ((key + tune - 69) / 12.0)


def _rc(n):
    return 0.5 - 0.5 * np.cos(np.pi * (np.arange(n) + 0.5) / max(1, n))


def pulse_note(P, key, vel=1.0, sr=SR, os_=OS, phase0=None, sample=None, pad_ms=0.0):
    """Mode Pulse: exactly Length ms long, phase-locked, no tail. The amp envelope: 'aa' ms up, hold, 'ar' ms down, ending at Length."""
    n = int(round(P['len'] / 1000.0 * sr)); N = n * os_
    na, nr = max(1, int(P['aa'] / 1000 * sr)), max(1, int(P['ar'] / 1000 * sr))
    env = np.ones(n); env[:na] = _rc(na); env[n - nr:] *= _rc(nr)[::-1]
    f = np.full(N, key_hz(key)); lvl = np.repeat(env, os_) * vel
    ph0 = 0.0 if P['plock'] else (np.random.rand() if phase0 is None else phase0)
    y = voice(P, f, lvl, key, sr, os_, ph0, None, sample)[:n] * env * vel * 10 ** (P['level'] / 20.0)
    return np.concatenate([y, np.zeros(int(pad_ms / 1000 * sr))])


def hover_line(P, notes, total_s, sr=SR, os_=OS, adsr=(0.004, 0.0, 1.0, 0.06), sample=None):
    """Mode Hover, Mono: notes = [(start s, end s, key, velocity)]. Notes that touch are played legato (glide, no restart)."""
    N = int(total_s * sr) * os_; fs = sr * os_
    target = np.zeros(N); gate = np.zeros(N); vel = np.zeros(N); tn = np.zeros(N); last = -1; t_on = 0
    for (a, b, key, v) in notes:
        ia, ib = int(a * fs), min(N, int(b * fs)); legato = ia <= last + 2
        target[ia:] = np.log2(key_hz(key)); gate[ia:ib] = 1; vel[ia:] = v
        if not legato:
            t_on = ia
        tn[ia:] = (np.arange(ia, N) - t_on) / fs; last = ib
    first = int(notes[0][0] * fs); target[:first] = target[first]; vel[:first] = notes[0][3]
    g = P.get('glide', 0.0) / 1000.0
    logf = signal.lfilter([1 - np.exp(-3.0 / (g * fs))], [1, -np.exp(-3.0 / (g * fs))], target, zi=[target[0] * np.exp(-3.0 / (g * fs))])[0] if g > 0 else target
    A, D, S, R = adsr; env = np.zeros(N); e = 0.0
    ca, cr = 1 - np.exp(-1 / (A * fs / 3)), 1 - np.exp(-1 / (R * fs / 3))
    for i in range(N):                      # a plain one-pole gate follower is enough for the lab
        e += ((1.0 if gate[i] else 0.0) - e) * (ca if gate[i] else cr); env[i] = e
    Pq = dict(P); Pq['_hover'] = True; Pq['cenv'] = P.get('cenv', 0.0)
    x = reactor(Pq, 2.0 ** logf, env * vel, notes[0][2], sr, os_, 0.0, tn, sample)
    y = dc_block(down(saturate(x, P['e115'], env * vel), os_), sr)
    if P['sub'] > -90:
        fo = (2.0 ** logf)[::os_][:len(y)] * 2.0 ** P['suboct']
        y = y + 10 ** (P['sub'] / 20.0) * np.sin(2 * np.pi * (np.cumsum(fo) / sr))
    return y * (env * vel)[::os_][:len(y)] * 10 ** (P['level'] / 20.0)
