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
