# task AS1 run 2: the three amplifiers of Proxima Centauri (Bend, Lattice, Beam), Omicron and Delta, Focus, the Emitters,
# Belly first, and the modes Tick and Beam. docs/alpha-centauri-dsp.md section 2 describes exactly what this file does.
# Run 3 added: the speaking reactor (talk.py) inside the readers, emitters as curves, the Field sends (sends=), warp_note.
#   Bend lives inside the emission (reactor.py: bend_warp, fold). Here: lattice(), beam(), render(), the mode functions.
import numpy as np
from scipy import signal
import reactor as R
import talk as T

SR = R.SR
# ---------- constants tuned in run 2 (every one is in the doc) ----------
CUBIC = np.sqrt([1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13])       # a simple cubic crystal: sqrt(h^2 + k^2 + l^2); 7 cannot be made
HEX = np.sqrt([1, 3, 4, 7, 9, 12, 13, 16, 19, 21, 25, 27])      # a hexagonal sheet: sqrt(h^2 + h k + k^2)
_w = 'LSLLSLSLLSL'                                              # the Fibonacci chain: long steps 0.618, short steps 0.382 (their ratio is golden)
QUASI = 1.0 + np.concatenate([[0.0], np.cumsum([0.6180339887 if ch == 'L' else 0.3819660113 for ch in _w])])
HARM = np.arange(1.0, 13.0)
SHAPES = [CUBIC, HEX, QUASI, HARM]
LAT_TILT = 0.5         # mode k's level = ratio^-0.5
LAT_DAMP = 0.8         # mode k's ring time = Ring x ratio^-0.8 (higher modes die sooner, like a real object)
LAT_FIXED_HZ = 261.626 # Fixed: the crystal's lowest mode sits on C4 x Size, whatever the note
LAT_GAIN = 1.0         # with the level rule of 2.3 a tick or a held note through the crystal lands within about 10 dB of the reactor alone
LAT_TOP = 0.45         # modes above 0.45 x sr are left out
STRIKE_MIN_S, STRIKE_SPAN = 0.002, 1000.0   # Strike 0 %: the reactor feeds the crystal for 2 ms; x 1000 over the range; from 98 %: always
BEAM_TOP = 1.0 / 8     # the comb's pitch is held under sr / 8
FOCUS_CENTS = 35.0     # Spread Detune: Lattice -35, Beam +35 cents at Focus 0 (times (1 - Focus)^1.5)
FOCUS_STEPS = [(0, 0), (12, 0), (12, 7), (12, 19), (24, 19)]    # Spread Interval: semitones of Lattice and Beam in the five zones
FOCUS_MS = 45.0        # Spread Time: Lattice 45 ms, Beam 90 ms late at Focus 0 (times (1 - Focus)^2)
FOCUS_FAN = 0.7        # Lattice goes 70 % left, Beam 70 % right at Focus 0 (added to the emitters' own places)
TILT_HZ = 1000.0       # the emitters' tilt filter turns around 1 kHz
TILT_DB = 9.0          # ... by up to 9 dB each way
TILT_TRIM = 3.0        # ... and the whole emitter comes down by up to 3 dB so the middle does not get louder
BELLY_HZ = 150.0       # below this the output is mono (the side signal is high-passed, 12 dB an octave)
SEND_MIN = 0.3         # an emitter in the centre still sends 30 % to the Field; at the rim 100 % (run 3)
BEAM_LEN = 1.0         # mode Beam: the note lasts Time x 1.0

DEFAULTS2 = dict(config='Delta', asel=1, a1=0.0, a1amt=0.0, lens=0.5, folds=0.0, a2=-90.0, a2amt=0.5, lshape=0.0, lsize=1.0, lfix=0,
                 lring=400.0, a3=-90.0, a3amt=0.6, bsweep=2.0, btime=80.0, bpol='All', focus=1.0, fshape='Detune',
                 e1x=0, e1y=0, e2x=0, e2y=0, e3x=0, e3y=0, belly=1, ticks=1)


def P_(**kw):
    p = dict(R.DEFAULTS); p.update(DEFAULTS2); p.update(kw); return p


def lattice_ratios(shape):
    """Shape 0..1: Cubic (0), Hex (1/3), Quasi (2/3), Harmonic (1); between them each mode slides on a log scale."""
    x = min(max(shape, 0.0), 1.0) * 3.0; i = min(int(x), 2); t = x - i
    return np.exp((1 - t) * np.log(SHAPES[i]) + t * np.log(SHAPES[i + 1]))


def lattice(x, base_hz, shape, ring_ms, n_exc, sr=SR):
    """12 two-pole resonators in parallel. base_hz = the lowest mode. n_exc: how many samples the feed lasts (None = always)."""
    y = np.zeros(len(x))
    for rk in lattice_ratios(shape):
        fk = base_hz * rk
        if fk >= LAT_TOP * sr or fk < 16.0:
            continue
        t60 = ring_ms / 1000.0 * rk ** -LAT_DAMP; r = np.exp(-6.908 / (t60 * sr)); w = 2 * np.pi * fk / sr
        g = rk ** -LAT_TILT * max(1 - r, 0.0 if n_exc is None else 1.0 / n_exc)   # level: the same whether struck or fed for long
        y += signal.lfilter([g, 0.0, -g], [1.0, -2 * r * np.cos(w), r * r], x)
    return LAT_GAIN * y


def beam(x, f_hz, fb, pol='All', sr=SR):
    """A comb with a moving delay: y[n] = x[n] + s fb y[n - D], D = sr / f (All, s = +1) or sr / (2 f) (Odd, s = -1).
    The delayed value is read with a 4-point Lagrange interpolator. Output x sqrt(1 - fb^2)."""
    odd = pol == 'Odd'; s = -fb if odd else fb
    D = sr / np.minimum(np.maximum(f_hz, 16.0), BEAM_TOP * sr) / (2.0 if odd else 1.0)
    n = len(x); y = np.zeros(n + 4); xl = x.tolist(); Dl = D.tolist(); yl = [0.0] * (n + 4)
    for i in range(n):
        d = Dl[i]; k = int(d); fr = d - k; j = i - k + 4          # yl index offset 4 keeps the first reads at zero
        if j - 2 < 0:
            v = 0.0
        else:
            a, b, c, e = yl[j + 1], yl[j], yl[j - 1], yl[j - 2]   # samples at delays k-1, k, k+1, k+2
            v = (-fr * (fr - 1) * (fr - 2) / 6.0) * a + ((fr + 1) * (fr - 1) * (fr - 2) / 2.0) * b + (-(fr + 1) * fr * (fr - 2) / 2.0) * c + ((fr + 1) * fr * (fr - 1) / 6.0) * e
        yl[i + 4] = xl[i] + s * v
    return np.sqrt(1 - fb * fb) * np.array(yl[4:])


def tilt(x, ty, sr=SR):
    """Emitter up and down: ty -1..1 (a number or a curve). One one-pole split at 1 kHz; lows and highs move by -+9 dB."""
    if not isinstance(ty, np.ndarray) and ty == 0:
        return x
    k = 1 - np.exp(-2 * np.pi * TILT_HZ / sr); lp = signal.lfilter([k], [1, k - 1], x)
    return 10 ** (-TILT_TRIM * abs(ty) / 20.0) * (10 ** (-TILT_DB * ty / 20.0) * lp + 10 ** (TILT_DB * ty / 20.0) * (x - lp))


def belly_mono(L, Rr, sr=SR):
    """Always on: the side signal is high-passed at 150 Hz (two poles), so everything under it is mono."""
    sos = signal.butter(2, BELLY_HZ, 'high', fs=sr, output='sos'); M = 0.5 * (L + Rr); S = signal.sosfilt(sos, 0.5 * (L - Rr))
    return M + S, M - S


def focus_plan(P):
    """What Focus does to the three amplifiers: pitch ratios, delays in seconds, pan offsets."""
    u = 1.0 - P['focus']; rat = [1.0, 1.0, 1.0]; dly = [0.0, 0.0, 0.0]
    if isinstance(u, np.ndarray):                               # the lab's automation of Focus (Spread Detune only)
        c = FOCUS_CENTS * u ** 1.5; return [1.0, 2 ** (-c / 1200.0), 2 ** (c / 1200.0)], dly, [0.0, -FOCUS_FAN * u, FOCUS_FAN * u]
    if u > 0:
        if P['fshape'] == 'Detune':
            c = FOCUS_CENTS * u ** 1.5; rat = [1.0, 2 ** (-c / 1200.0), 2 ** (c / 1200.0)]
        elif P['fshape'] == 'Interval':
            a, b = FOCUS_STEPS[min(4, int(u * 5 + 1e-9))]; rat = [1.0, 2 ** (a / 12.0), 2 ** (b / 12.0)]
        else:
            d = FOCUS_MS / 1000.0 * u * u; dly = [0.0, d, 2 * d]
    return rat, dly, [0.0, -FOCUS_FAN * u, FOCUS_FAN * u]


def render(P, f, lvl, tn, key, base_hz, sr=SR, os_=R.OS, max_n=None, gate=None, sample=None, beam_follows=False, tail_s=0.0, parts=None, sends=None):
    """One voice through everything of run 2. f, lvl, tn: pitch, level (velocity x amp envelope) and seconds since the
    note start, at the oversampled rate. base_hz: the note's pitch for the Lattice. Returns left and right at sr."""
    P = {k: (v[:len(f)] if isinstance(v, np.ndarray) and len(v) > len(f) else v) for k, v in P.items()}     # the lab's curves may be longer than the note
    if tail_s > 0:                                              # room for the crystal and the comb to ring out
        n = int(tail_s * sr) * os_; n0 = len(f)
        P = {k: (np.concatenate([v, np.full(n, v[-1])]) if isinstance(v, np.ndarray) and len(v) == n0 else v) for k, v in P.items()}
        f = np.concatenate([f, np.full(n, f[-1])]); lvl = np.concatenate([lvl, np.zeros(n)]); tn = np.concatenate([tn, tn[-1] + np.arange(1, n + 1) / (sr * os_)])
    on = [P['a1'] > -90, P['a2'] > -90, P['a3'] > -90]
    if P['config'] == 'Omicron':
        on = [i + 1 == P['asel'] and on[i] for i in range(3)]
    rat, dly, fan = focus_plan(P); amp = lvl[::os_]; t1 = tn[::os_]; N = len(amp); memo = {}

    def reader(ratio, bent):
        k = (id(ratio) if isinstance(ratio, np.ndarray) else ratio, bent)
        if k not in memo:
            w = dict(m=P['a1amt'], lens=P['lens']) if bent else None
            x = R.reactor(P, f * ratio, lvl, key, sr, os_, 0.0, tn, sample, None, w, P['folds'] if bent else 0.0, max_n)
            if P.get('_talk') is not None:                      # run 3: the reactor speaks (talk.py)
                x = T.speak(P, x, f * ratio, lvl, key, tn, P['_talk'], sr, os_, w, P['folds'] if bent else 0.0, sample)
            memo[k] = R.dc_block(R.down(R.saturate(x, P['e115'], lvl), os_), sr)[:N] * amp
        return memo[k]

    plain = all(isinstance(P[k], (int, float)) and P[k] <= 0 for k in ('a1amt', 'folds'))
    outs = [np.zeros(N), np.zeros(N), np.zeros(N)]
    if on[0]:
        outs[0] = reader(rat[0], not plain) * 10 ** (P['a1'] / 20.0)
    if on[1]:
        st = P['a2amt']; tau = None if st >= 0.98 else STRIKE_MIN_S * STRIKE_SPAN ** st
        x = reader(rat[1], False); x = x if tau is None else x * np.exp(-t1 / tau)
        r2 = float(np.mean(rat[1])); base = (LAT_FIXED_HZ if P['lfix'] else base_hz * r2) * P['lsize']
        nx = None if tau is None else tau * sr
        if max_n is not None:                                   # mode Tick: the feed is the few emissions themselves
            nx = min(max_n * sr / (base_hz * r2), 1e18 if nx is None else nx)
        outs[1] = lattice(x, base, P['lshape'], P['lring'], nx, sr) * 10 ** (P['a2'] / 20.0)
    if on[2]:
        fb = (f * rat[2])[::os_][:N]
        if not beam_follows:
            fb = fb * 2.0 ** (P['bsweep'] * np.exp(-3.0 * t1 / (P['btime'] / 1000.0)))
        outs[2] = beam(reader(rat[2], False), fb, P['a3amt'], P['bpol'], sr) * 10 ** (P['a3'] / 20.0)
    if gate is not None:                                        # mode Pulse: the crystal and the comb are cut at Length too
        gg = np.concatenate([gate, np.zeros(max(0, N - len(gate)))])[:N]; outs[1] = outs[1] * gg; outs[2] = outs[2] * gg
    if parts is not None:
        parts.extend(outs)
    L = np.zeros(N); Rr = np.zeros(N); SL = np.zeros(N); SR_ = np.zeros(N)
    cv = lambda v: v[::os_][:N] if isinstance(v, np.ndarray) else v          # a curve (oversampled) or a number
    for i in range(3):
        if not on[i]:
            continue
        y = outs[i]
        if dly[i] > 0:
            d = int(round(dly[i] * sr)); y = np.concatenate([np.zeros(d), y[:N - d]])
        ex, ey = cv(P['e%dx' % (i + 1)]) / 100.0, cv(P['e%dy' % (i + 1)]) / 100.0
        y = tilt(y, ey, sr)
        pan = 0.0 if P['belly'] else np.clip(ex + cv(fan[i]), -1, 1)
        th = (pan + 1) * np.pi / 4; yl, yr = np.sqrt(2) * np.cos(th) * y, np.sqrt(2) * np.sin(th) * y
        L += yl; Rr += yr
        s = SEND_MIN + (1 - SEND_MIN) * np.minimum(1.0, ex * ex + ey * ey)   # run 3: how much of this emitter reaches the Field
        SL += s * yl; SR_ += s * yr
    if sends is not None:                                       # the Field's input (the Sub never goes there)
        gg = 10 ** (P['level'] / 20.0); sends.append((SL * gg, SR_ * gg))
    if P['sub'] > -90:                                          # the Sub: straight to the centre, past the amplifiers
        fo = f[::os_][:N] * 2.0 ** P['suboct'] * P.get('_subrat', 1.0); s = 10 ** (P['sub'] / 20.0) * np.sin(2 * np.pi * (np.cumsum(fo) / sr - fo[0] / sr)) * amp
        L += s; Rr += s
    L, Rr = belly_mono(L, Rr, sr)
    g = 10 ** (P['level'] / 20.0)
    return L * g, Rr * g


# ---------- the modes ----------
def _const(P, key, n, vel, env=None, sr=SR, os_=R.OS):
    N = n * os_; e = np.ones(n) if env is None else env
    return np.full(N, R.key_hz(key)), np.repeat(e, os_) * vel, np.arange(N) / (sr * os_)


def tick_note(P, key, vel=1.0, sr=SR, tail=None, **kw):
    """Mode Tick: exactly 'ticks' emissions, then the reactor is silent; the crystal and the comb ring out."""
    f0 = R.key_hz(key); n = int(np.ceil(P['ticks'] / f0 * sr)) + 2
    f, lvl, tn = _const(P, key, n, vel, sr=sr)
    tail = (min(P['lring'] / 1000.0 * 1.2, 4.0) if P['a2'] > -90 else 0.0) + (0.25 if P['a3'] > -90 else 0.0) + 0.002 if tail is None else tail
    return render(P, f, lvl, tn, key, f0, sr, max_n=P['ticks'], tail_s=tail, **kw)


def beam_note(P, key, vel=1.0, sr=SR, os_=R.OS, **kw):
    """Mode Beam: one-shot. The note's pitch itself starts Sweep octaves away and lands on the key in Time; the comb follows it."""
    T = P['btime'] / 1000.0; n = max(int(BEAM_LEN * T * sr), 64); t = np.arange(n) / sr
    nr = max(2, min(int(0.003 * sr), n // 4)); env = np.exp(-3.0 * t / T) ** P.get('bdecay', 1.0); env[:int(0.0005 * sr) + 1] *= R._rc(int(0.0005 * sr) + 1); env[n - nr:] *= R._rc(nr)[::-1]
    tt = np.arange(n * os_) / (sr * os_)
    f = R.key_hz(key) * 2.0 ** (P['bsweep'] * np.exp(-3.0 * tt / T)); f = np.minimum(f, 0.2 * sr)
    Q = dict(P, cenv=P.get('cenv', 0.0))
    return render(Q, f, np.repeat(env, os_) * vel, tt, key, R.key_hz(key), sr, os_, beam_follows=True, tail_s=0.15 if P['a3'] > -90 or P['a2'] > -90 else 0.0, **kw)


def pulse_note(P, key, vel=1.0, sr=SR, **kw):
    """Mode Pulse through the amplifiers: still exactly Length long (the sum is gated again, so the crystal cannot leave a tail)."""
    n = int(round(P['len'] / 1000.0 * sr)); na, nr = max(1, int(P['aa'] / 1000 * sr)), max(1, int(P['ar'] / 1000 * sr))
    env = np.ones(n); env[:na] = R._rc(na); env[n - nr:] *= R._rc(nr)[::-1]
    f, lvl, tn = _const(P, key, n, vel, env, sr)
    return render(P, f, lvl, tn, key, R.key_hz(key), sr, gate=env, **kw)


def hover_line(P, notes, total_s, sr=SR, os_=R.OS, adsr=(0.004, 0.0, 1.0, 0.06), **kw):
    """Mode Hover through the amplifiers (the curves are built as in reactor.hover_line). The Lattice is tuned to the first note."""
    N = int(total_s * sr) * os_; fs = sr * os_
    target = np.zeros(N); gate = np.zeros(N); vel = np.zeros(N); tn = np.zeros(N); last = -1; t_on = 0
    for (a, b, key, v) in notes:
        ia, ib = int(a * fs), min(N, int(b * fs)); legato = ia <= last + 2
        target[ia:] = np.log2(R.key_hz(key)); gate[ia:ib] = 1; vel[ia:] = v
        if not legato:
            t_on = ia
        tn[ia:] = (np.arange(ia, N) - t_on) / fs; last = ib
    first = int(notes[0][0] * fs); target[:first] = target[first]; vel[:first] = notes[0][3]
    g = P.get('glide', 0.0) / 1000.0
    if g > 0:
        q = np.exp(-3.0 / (g * fs)); target = signal.lfilter([1 - q], [1, -q], target, zi=[target[0] * q])[0]
    if P.get('_pitch_oct') is not None:                         # run 3: Abduction's pull on the pitch (octaves, a curve)
        target = target + P['_pitch_oct'][:N]
    A, D, S, Rl = adsr; ca, cr = 1 - np.exp(-1 / (A * fs / 3)), 1 - np.exp(-1 / (Rl * fs / 3))
    env = np.zeros(N); e = 0.0; gl = gate.tolist()
    for i in range(N):
        e += ((1.0 - e) * ca) if gl[i] else (-e * cr); env[i] = e
    Q = dict(P); Q['_hover'] = True
    return render(Q, 2.0 ** target, env * vel, tn, notes[0][2], R.key_hz(notes[0][2]), sr, os_, **kw)


def warp_note(P, B, key, length_s, pull, shot=True, vel=1.0, sr=SR, os_=R.OS, attack_s=None, hold_s=0.0, **kw):
    """Mode Warp (run 3): over Length the note goes from the patch to State B (Morph 0 to 100 %) and the Abduction pull runs
    by itself (pull = space.abduct's curves over the note). One-shot: cut at Length (3 ms). Else it holds at the target."""
    import space as S
    n = int((length_s + (0.0 if shot else hold_s)) * sr); N = n * os_; tt = np.arange(N) / (sr * os_); w = np.clip(tt / length_s, 0.0, 1.0)
    Q = S.morph(P, B, w); Q['charge'] = Q['charge'] * 2.0 ** pull['charge'][:N]
    att = length_s if attack_s is None else attack_s; env = np.minimum(1.0, (np.arange(n) / sr) / max(att, 1e-4)) ** 2
    nr = int(0.003 * sr); env[n - nr:] *= R._rc(nr)[::-1]
    f = R.key_hz(key) * 2.0 ** pull['pitch'][:N]
    return render(Q, np.minimum(f, 0.2 * sr), np.repeat(env, os_) * vel, tt, key, R.key_hz(key), sr, os_, gate=env, **kw)
