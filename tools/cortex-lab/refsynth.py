# for: task CX-L1 (15 Dec 2026)
# The engine's side, written in plain numpy (float64) exactly as docs/cortex-dsp.md says: the decoder one frame at a time from
# a .cortex file, the controls, the harmonic bank and the noise layer at any sample rate (48 kHz in the references), with the
# noise generator the engine uses. CX-E1 ports this; export.py checks it against the PyTorch model it was trained as.
import math
import numpy as np
from common import N_HARM, N_NOISE, FRAME_RATE

LN10 = math.log(10.0)


def exp_sigmoid(x):
    return 2.0 * (1.0 / (1.0 + np.exp(-x))) ** LN10 + 1e-7


def sigmoid(x):
    return 1.0 / (1.0 + np.exp(-x))


class Model:
    def __init__(self, header, T):
        self.h, self.T = header, {k: np.asarray(v, np.float64) for k, v in T.items()}
        self.H = header['hidden']
        self.state = np.zeros(self.H)

    def reset(self):
        self.state = np.zeros(self.H)

    def step(self, x, emb=None):
        """one control frame: x (5,) -> raw (129,), act (H,). GRU gates in the order r, z, n (PyTorch):
        r = s(Wir x + bir + Whr h + bhr); z = s(Wiz x + biz + Whz h + bhz); n = tanh(Win x + bin + r * (Whn h + bhn));
        h' = (1 - z) * n + z * h; a = relu(D1 [h', x] + b1); raw = D2 a + b2"""
        T, H, h = self.T, self.H, self.state
        xin = x if emb is None else np.concatenate([x, emb])
        gi = T['gru.w_ih'] @ xin + T['gru.b_ih']
        gh = T['gru.w_hh'] @ h + T['gru.b_hh']
        r = sigmoid(gi[:H] + gh[:H])
        z = sigmoid(gi[H:2 * H] + gh[H:2 * H])
        n = np.tanh(gi[2 * H:] + r * gh[2 * H:])
        h = (1 - z) * n + z * h
        self.state = h
        a = np.maximum(0.0, T['d1.w'] @ np.concatenate([h, x]) + T['d1.b'])
        return T['d2.w'] @ a + T['d2.b'], a

    def run(self, X, emb=None):
        self.reset()
        R, A = [], []
        for x in X:
            r, a = self.step(np.asarray(x, np.float64), emb)
            R.append(r); A.append(a)
        return np.array(R), np.array(A)


def controls(raw, f0, band_hz, nyq):
    """-> harmonic amplitudes (T,64), noise band gains (T,64). Harmonic k (1..64) exists while k * f0 < min(band_hz, nyq)."""
    amp = exp_sigmoid(raw[:, :1])
    dist = exp_sigmoid(raw[:, 1:1 + N_HARM])
    k = np.arange(1, N_HARM + 1)
    dist = dist * (np.asarray(f0)[:, None] * k < min(band_hz, nyq))
    dist = dist / (dist.sum(1, keepdims=True) + 1e-7)
    return amp * dist, exp_sigmoid(raw[:, 1 + N_HARM:] - 5.0)


def frame_lerp(c, hop):
    """(T+1, C) -> (T*hop, C): sample n of block k = c[k] + (c[k+1] - c[k]) * (n - k*hop) / hop"""
    c = np.asarray(c, np.float64)
    if c.ndim == 1:
        c = c[:, None]
    w = np.arange(hop) / hop
    y = c[:-1, None, :] + (c[1:] - c[:-1])[:, None, :] * w[None, :, None]
    return y.reshape(-1, c.shape[1])


def harmonic(harm, f0, sr):
    hop = int(round(sr / FRAME_RATE))
    A = frame_lerp(harm, hop)
    f = frame_lerp(f0, hop)[:, 0]
    phi = np.cumsum(2 * np.pi * f / sr)      # phi(n) = phi(n-1) + 2 pi f0(n) / sr, phi(-1) = 0 (the engine keeps it in [0, 2 pi))
    k = np.arange(1, N_HARM + 1)
    return (A * np.sin(np.mod(phi, 2 * np.pi)[:, None] * k)).sum(1)


class XorShift32:
    """the noise generator: x ^= x << 13; x ^= x >> 17; x ^= x << 5 (32-bit); value = (x >> 8) * 2^-23 - 1, in [-1, 1)"""

    def __init__(self, seed=0x9E3779B9):
        self.x = seed & 0xffffffff

    def block(self, n):
        out = np.empty(n)
        x = self.x
        for i in range(n):
            x ^= (x << 13) & 0xffffffff
            x ^= x >> 17
            x ^= (x << 5) & 0xffffffff
            out[i] = (x >> 8) * (1.0 / (1 << 23)) - 1.0
        self.x = x
        return out


def band_gain_at(noise_row, f, band_hz):
    d = band_hz / N_NOISE
    if f >= band_hz:
        return 0.0
    p = f / d - 0.5
    if p <= 0:
        return noise_row[0]
    if p >= N_NOISE - 1:
        return noise_row[-1]
    i = int(math.floor(p)); t = p - i
    return noise_row[i] * (1 - t) + noise_row[i + 1] * t


def noise(noise_g, sr, band_hz, noise_ref_sr, rng=None):
    """frame k (k = 0..T): 2*hop values from the generator -> rfft -> times the band gain at each bin (bin j at j * sr / (2 hop) Hz)
    -> irfft -> times periodic Hann(2 hop) -> times sqrt(sr / noise_ref_sr) -> added at samples k*hop - hop .. k*hop + hop."""
    hop = int(round(sr / FRAME_RATE)); N = 2 * hop
    rng = rng or XorShift32()
    T1 = len(noise_g)
    w = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(N) / N)
    bins = np.arange(hop + 1) * sr / N
    out = np.zeros((T1 + 1) * hop)
    sc = math.sqrt(sr / noise_ref_sr)
    for k in range(T1):
        u = rng.block(N)
        G = np.array([band_gain_at(noise_g[k], f, band_hz) for f in bins])
        y = np.fft.irfft(np.fft.rfft(u) * G, N) * w * sc
        a = k * hop - hop
        lo = max(a, 0)
        out[lo:a + N] += y[lo - a:]
    return out[:(T1 - 1) * hop]


# ---------------------------------------------------------------------------------------------------------------------
# v2 (task CX-L2): wavetable, shaper and room layers; docs/cortex-dsp.md section 7. Same decoder step (outputs 150).
from common import N_WT, WT_HARM, WT_LEN, N_SHAPE, SHAPE_ORDER, DC_POINTS

O_WTA, O_WTW = 129, 130
O_SDR = O_WTW + N_WT
O_SGN = O_SDR + N_SHAPE


def softmax(x):
    e = np.exp(x - x.max(-1, keepdims=True))
    return e / e.sum(-1, keepdims=True)


def cheb(x, order):
    out = [x]; t0, t1 = np.ones_like(x), x
    for _ in range(order - 1):
        t0, t1 = t1, 2 * x * t1 - t0
        out.append(t1)
    return np.stack(out, -1)


def controls2(raw, f0, band_hz, nyq, waves, shape):
    """-> dict: harm (T,64), noise (T,64), wt (T,128,2) mixed wave coefficients, drive (T,2), sgain (T,2), scoef (T,2,12),
    sdc (T,2). Everything that has harmonics is cut where k * f0 >= min(band_hz, sr / 2) for that frame."""
    top = min(band_hz, nyq)
    f0 = np.asarray(f0, np.float64)
    harm, noi = controls(raw[:, :129], f0, band_hz, nyq)
    wta = exp_sigmoid(raw[:, O_WTA:O_WTA + 1] - 2.0)
    wtw = softmax(raw[:, O_WTW:O_WTW + N_WT])
    kw = np.arange(1, WT_HARM + 1)
    wm = (f0[:, None] * kw < top)
    coef = np.einsum('tw,wkc->tkc', wtw, np.asarray(waves, np.float64)) * (wta * wm)[..., None]
    drive = sigmoid(raw[:, O_SDR:O_SDR + N_SHAPE])
    sgain = exp_sigmoid(raw[:, O_SGN:O_SGN + N_SHAPE] - 3.0)
    js = np.arange(1, SHAPE_ORDER + 1)
    sm = (f0[:, None] * js < top)
    scoef = np.asarray(shape, np.float64)[None] * sm[:, None, :]
    th = np.cos(2 * np.pi * (np.arange(DC_POINTS) + 0.5) / DC_POINTS)
    Tm = cheb(drive[..., None] * th, SHAPE_ORDER)                     # (T,S,M,J)
    sdc = (Tm * scoef[:, :, None, :]).sum(-1).mean(-1)
    return dict(harm=harm, noise=noi, wt=coef, drive=drive, sgain=sgain, scoef=scoef, sdc=sdc)


def wave_tables(coef):
    """(T,128,2) -> (T,2048): table[m] = sum_k a_k sin(2 pi k m / 2048) + b_k cos(2 pi k m / 2048)"""
    X = np.zeros((coef.shape[0], WT_LEN // 2 + 1), np.complex128)
    X[:, 1:WT_HARM + 1] = (coef[..., 1] - 1j * coef[..., 0]) * (WT_LEN / 2)
    return np.fft.irfft(X, WT_LEN)


def phase_run(f0, sr):
    hop = int(round(sr / FRAME_RATE))
    f = frame_lerp(f0, hop)[:, 0]
    return np.mod(np.cumsum(2 * np.pi * f / sr), 2 * np.pi), hop


def wavetable(coef, f0, sr):
    phi, hop = phase_run(f0, sr)
    tab = wave_tables(coef)
    N = WT_LEN
    p = phi / (2 * np.pi) * N
    i0 = np.floor(p).astype(np.int64) % N; fr = p - np.floor(p); i1 = (i0 + 1) % N
    T = len(f0) - 1
    k = np.repeat(np.arange(T), hop)
    w = np.tile(np.arange(hop) / hop, T)
    ya = tab[k, i0] + (tab[k, i1] - tab[k, i0]) * fr
    yb = tab[k + 1, i0] + (tab[k + 1, i1] - tab[k + 1, i0]) * fr
    return ya + (yb - ya) * w


def shaper(c, f0, sr):
    phi, hop = phase_run(f0, sr)
    cs = np.cos(phi)
    d = frame_lerp(c['drive'], hop); g = frame_lerp(c['sgain'], hop); dc = frame_lerp(c['sdc'], hop)
    T1, S, J = c['scoef'].shape
    sc = frame_lerp(c['scoef'].reshape(T1, S * J), hop).reshape(-1, S, J)
    Tn = cheb(d * cs[:, None], J)
    return (g * ((Tn * sc).sum(-1) - dc)).sum(-1)


def harmonic2(harm, f0, sr):
    return harmonic(harm, f0, sr)


def room(dry, ir):
    """y = dry + (dry * room): causal linear convolution with the model's impulse (48 kHz; resample it for other rates)"""
    n = len(dry) + len(ir)
    nf = 1 << (n - 1).bit_length()
    wet = np.fft.irfft(np.fft.rfft(dry, nf) * np.fft.rfft(ir, nf), nf)[:len(dry)]
    return dry + wet


def play2(h, T, X, f0, sr=48000, rng=None, layers=('harmonic', 'noise', 'wavetable', 'shaper', 'room'), emb=None, room_i=0):
    """decoder + all layers of a v2 model -> (audio, parts dict, raw, act)"""
    m = Model(h, T)
    raw, act = m.run(X, emb)
    c = controls2(raw, f0, h['band_hz'], sr / 2, T['waves'], T['shape'])
    parts = {}
    if 'harmonic' in layers:
        parts['harmonic'] = harmonic(c['harm'], f0, sr)
    if 'noise' in layers:
        parts['noise'] = noise(c['noise'], sr, h['band_hz'], h['noise_ref_sr'], rng)
    if 'wavetable' in layers:
        parts['wavetable'] = wavetable(c['wt'], f0, sr)
    if 'shaper' in layers:
        parts['shaper'] = shaper(c, f0, sr)
    dry = sum(parts.values())
    ir = np.asarray(T['room'], np.float64)
    if ir.ndim == 2:
        ir = ir[room_i]
    y = room(dry, ir) if 'room' in layers else dry
    return y, parts, raw, act, c
