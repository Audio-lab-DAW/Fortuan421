# task AS1 run 3: Abduction (the pull), mode Warp, the Waves with Flight, and the Field (glassy space, shimmer, echo) of
# Proxima Centauri. docs/alpha-centauri-dsp.md sections 3.5 to 3.8 describe exactly what this file does.
import numpy as np
from scipy import signal
import reactor as R

SR = R.SR
PHI = 1.6180339887
# ---------- Abduction ----------
ABD_CURVE = 2.0        # the pull is (time / Time)^2: slow at first, fastest when it arrives
ABD_CHARGE = 0.5       # Charge moves half as many octaves as the pitch (on top of following it)
WOB_PITCH = 0.25       # Wobble 100 %: the pitch swings +-0.25 octave when the pull has arrived (times the pull's progress)
WOB_CHARGE = 1.0       # ... and Charge +-1 octave, a quarter turn behind the pitch
WOB_SPEED = 1.0        # the wobble's rate grows from Rate to Rate x (1 + 1.0) while the pull arrives


def abduct(n, fs, press_s, release_s, direction='Up', depth=2.0, time_ms=1000.0, wob=0.4, rate=8.0, snap_ms=30.0, hold=0):
    """The pull from press to release (release_s None = held to the end). Returns c (0..1, how far it has pulled),
    pitch (octaves to add to the note), charge (octaves to add to Charge). The emitters use c (emitters())."""
    t = np.arange(n) / fs; T = time_ms / 1000.0; sg = 1.0 if direction == 'Up' else -1.0
    p = np.clip((t - press_s) / T, 0.0, 1.0)                    # progress
    ph = 2 * np.pi * rate * np.cumsum((t >= press_s) * (1.0 + WOB_SPEED * p)) / fs
    c = p ** ABD_CURVE; w = wob * p ** 1.5                      # the wobble grows a little later than the pull
    if release_s is not None and not hold:
        i = min(n - 1, int(release_s * fs)); k = np.clip(1.0 - (t - release_s) / max(snap_ms / 1000.0, 1.0 / fs), 0.0, 1.0)
        c[i:] = c[i] * k[i:]; w[i:] = w[i] * k[i:]
    elif release_s is not None:                                 # Hold: the pull stays where it is, the wobble dies in Snap
        i = min(n - 1, int(release_s * fs)); k = np.clip(1.0 - (t - release_s) / max(snap_ms / 1000.0, 1.0 / fs), 0.0, 1.0)
        c[i:] = c[i]; w[i:] = w[i] * k[i:]
    return dict(c=c, pitch=sg * depth * c + WOB_PITCH * w * np.sin(ph), charge=sg * ABD_CHARGE * depth * c + WOB_CHARGE * w * np.sin(ph - 0.5 * np.pi) * (ph > 0))


def emitters(P, c, direction='Up'):
    """The emitters are drawn to the middle of the top rim (Up: bright) or the bottom rim (Down: dark)."""
    sg = 100.0 if direction == 'Up' else -100.0; Q = dict(P)
    for i in (1, 2, 3):
        Q['e%dx' % i] = P['e%dx' % i] * (1.0 - c); Q['e%dy' % i] = P['e%dy' % i] + (sg - P['e%dy' % i]) * c
    return Q


# ---------- the Waves ----------
def wave(n, fs, rate_hz, shape='Sine', seed=115, which=1, phase=0.0):
    """One Wave, -1..1. The phase is counted from the song's start (so a bar repeats exactly)."""
    ph = phase + np.arange(n) * rate_hz / fs; fr = ph - np.floor(ph)
    if shape == 'Sine':
        return np.sin(2 * np.pi * fr)
    if shape == 'Triangle':
        return np.where(fr < 0.25, 4 * fr, np.where(fr < 0.75, 2 - 4 * fr, 4 * fr - 4))
    if shape == 'Saw':                                          # falls from 1 to -1: a pump
        y = 1.0 - 2.0 * fr
    elif shape == 'Square':
        y = np.where(fr < 0.5, 1.0, -1.0)
    else:                                                       # Flight: a new seeded place every period, a smooth path between them
        return R.flight(n, rate_hz, fs, seed, 200 + which)
    q = np.exp(-1.0 / (0.001 / 3.0 * fs))                       # the jumps of Saw and Square take 1 ms
    return signal.lfilter([1 - q], [1, -q], y, zi=[y[0] * q])[0]


def morph(A, B, w):
    """Mode Warp and Morph: every continuous control goes from state A to state B along w (0..1). Times, rates and Charge
    move on a log scale, the rest in their own units. The lab can only bend the controls its reactor takes as curves."""
    Q = dict(A)
    for k, vb in B.items():
        va = A[k]
        Q[k] = va * (vb / va) ** w if k in ('charge', 'lring', 'btime', 'ctime', 'lsize') else va + (vb - va) * w
    return Q


# ---------- the Field: a small glassy space ----------
FIELD_BASE_MS = 19.0   # the shortest of the eight delay lines; the others are golden steps: x PHI^(k / 3.5)
FIELD_T60 = (0.3, 8.0) # Space 0 %: 0.3 s; 100 %: 0.3 x 8 = 2.4 s
FIELD_LP = 5000.0      # the loss in the loop: above about 5 kHz the space dies in ...
FIELD_HF = 0.6         # ... 60 % of the time (glass: little is lost at the top); a one-pole split per line
FIELD_HP = 150.0       # the Field's and the Echo's input: nothing under 150 Hz goes in (two poles)
FIELD_AP = ((5.3, 0.6), (7.9, 0.6), (3.1, 0.5))   # three all-pass stages in front (ms, gain), left; right is 7 % longer
FIELD_GAIN = 0.38      # run 4: wet level = 0.38 x Space x 8^(-Space / 2): the room gets longer, not louder (3 dB under the dry sound at 100 %)
SHIM_WIN_MS = 80.0     # the Shimmer's pitch shifter: two 80 ms windows, one octave up
SHIM_MAX = 0.60        # Shimmer 100 %: 60 % of the shifted space is fed back in, times (1 - 0.5 Space) so a long space cannot run away
ECHO_LP, ECHO_HP = 6000.0, 200.0
ECHO_TO_FIELD = 0.3    # 30 % of the echoes also go into the Field


def _ap(x, ms, g, sr):
    d = max(1, int(round(ms / 1000.0 * sr))); b = np.zeros(d + 1); a = np.zeros(d + 1); b[0] = -g; b[d] = 1.0; a[0] = 1.0; a[d] = -g
    return signal.lfilter(b, a, x)


def field_lengths(sr=SR):
    out = []
    for k in range(8):
        d = int(round(FIELD_BASE_MS / 1000.0 * sr * PHI ** (k / 3.5))) | 1
        while any(np.gcd(d, o) > 1 for o in out):
            d += 2                                              # no two lines share a divisor
        out.append(d)
    return out


def field(xl, xr, space, shim=0.0, sr=SR, tail_s=None):
    """The wet signal only (left, right), already times Space. Eight delay lines with a Householder mix, block by block."""
    if space <= 0:
        return np.zeros(len(xl)), np.zeros(len(xr))
    T60 = FIELD_T60[0] * FIELD_T60[1] ** space; tail = int((T60 * (1.3 + 1.5 * shim) if tail_s is None else tail_s) * sr)
    sos = signal.butter(2, FIELD_HP, 'high', fs=sr, output='sos'); n = len(xl) + tail
    inp = []
    for x, k in ((xl, 1.0), (xr, 1.07)):
        x = signal.sosfilt(sos, np.concatenate([x, np.zeros(tail)]))
        for ms, g in FIELD_AP:
            x = _ap(x, ms * k, g, sr)
        inp.append(x)
    D = field_lengths(sr); B = D[0]; g = [10 ** (-3.0 * d / (T60 * sr)) for d in D]
    buf = [np.zeros(n + B) for _ in D]; kl = 1 - np.exp(-2 * np.pi * FIELD_LP / sr); zs = [np.zeros(1) for _ in D]
    hf = [gk ** (1.0 / FIELD_HF - 1.0) for gk in g]
    wet = np.zeros(n + B); outL = np.zeros(n); outR = np.zeros(n); W = int(SHIM_WIN_MS / 1000.0 * sr)
    sgl = np.array([1, -1, 1, -1, 1, -1, 1, -1.0]); sgr = np.array([1, 1, -1, -1, 1, 1, -1, -1.0]); zsh = np.zeros(1); fbs = SHIM_MAX * shim * (1.0 - 0.5 * space)
    for a in range(0, n, B):
        b = min(n, a + B); m = b - a; v = np.zeros((8, m))
        for k, d in enumerate(D):
            lo = a - d
            seg = buf[k][max(lo, 0):max(lo + m, 0)]; seg = np.concatenate([np.zeros(m - len(seg)), seg])
            lp, zs[k] = signal.lfilter([kl], [1, kl - 1], seg, zi=zs[k]); v[k] = hf[k] * seg + (1 - hf[k]) * lp
        fb = v - (2.0 / 8.0) * v.sum(0)
        sh = np.zeros(m)
        if fbs > 0:                                             # the shifter reads the space's own output, one block (19 ms) back
            t = np.arange(a, b)
            for off in (0, W // 2):
                ph = (t + off) % W; idx = t - B - (W - ph); ok = idx >= 0
                sh += np.where(ok, wet[np.maximum(idx, 0)], 0.0) * np.sin(np.pi * ph / W) ** 2
        if fbs > 0:
            sh, zsh = signal.lfilter([kl], [1, kl - 1], sh, zi=zsh)                    # the shifted part loses its top, so it cannot climb for ever
        for k in range(8):
            buf[k][a:b] = (inp[0] if k % 2 == 0 else inp[1])[a:b] + fbs * sh + g[k] * fb[k]
        outL[a:b] = sgl @ v; outR[a:b] = sgr @ v; wet[a:b] = 0.25 * (outL[a:b] + outR[a:b])
    outL *= 0.75; outR *= 0.75
    wg = space * FIELD_GAIN * FIELD_T60[1] ** (-0.5 * space)
    return wg * outL, wg * outR


def echo(xl, xr, amount, time_s, fb, sr=SR, tail_s=None):
    """The synced echo: left, right, left ... The wet signal only, already times Echo."""
    if amount <= 0:
        return np.zeros(len(xl)), np.zeros(len(xr))
    d = int(round(time_s * sr)); reps = 1 if fb <= 0 else int(min(40, np.ceil(np.log(0.001) / np.log(max(fb, 1e-3))))) + 1
    tail = d * reps if tail_s is None else int(tail_s * sr); n = len(xl) + tail
    sos = signal.butter(2, FIELD_HP, 'high', fs=sr, output='sos'); x = signal.sosfilt(sos, 0.5 * (np.concatenate([xl, np.zeros(tail)]) + np.concatenate([xr, np.zeros(tail)])))
    kl = 1 - np.exp(-2 * np.pi * ECHO_LP / sr); rh = np.exp(-2 * np.pi * ECHO_HP / sr); L = np.zeros(n); Rr = np.zeros(n)
    for r in range(1, reps + 1):
        if r * d >= n:
            break
        x = signal.lfilter([1, -1], [1, -rh], signal.lfilter([kl], [1, kl - 1], x))    # every pass loses a little top and bottom
        (L if r % 2 else Rr)[r * d:] += fb ** (r - 1) * x[:n - r * d] * np.sqrt(2)
    return amount * L, amount * Rr


def space_out(dry, send, P, bpm, sr=SR):
    """Dry plus the Field and the Echo for one instrument. P: space, shim, echo, efb (0..1), ebeats (the echo time in beats)."""
    (dl, dr), (sl, sr_) = dry, send
    el, er = echo(sl, sr_, P.get('echo', 0.0), P.get('ebeats', 0.75) * 60.0 / bpm, P.get('efb', 0.3), sr)
    n = max(len(dl), len(el)); pad = lambda v, m: np.concatenate([v, np.zeros(m - len(v))])
    fl, fr = field(pad(sl, n) + ECHO_TO_FIELD * pad(el, n), pad(sr_, n) + ECHO_TO_FIELD * pad(er, n), P.get('space', 0.0), P.get('shim', 0.0), sr)
    n = max(n, len(fl))
    return pad(dl, n) + pad(el, n) + pad(fl, n), pad(dr, n) + pad(er, n) + pad(fr, n)
