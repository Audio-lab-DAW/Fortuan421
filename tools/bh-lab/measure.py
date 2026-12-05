# task BH1: the measures used to decide (tail length, attack kept, texture kept, clicks, pre-echo, triggers).
import numpy as np
from scipy import signal

SR = 44100


def db(v):
    return 20 * np.log10(np.maximum(np.abs(v), 1e-12))


def rms_env(x, win_ms=10.0, sr=SR):
    n = max(1, int(sr * win_ms / 1000))
    return np.sqrt(np.convolve(x * x, np.ones(n) / n, mode='same'))


def tail_len(x, t_on, t_end, drop_db=40.0, sr=SR):
    """Seconds from the onset until the 10 ms RMS level stays more than drop_db under the hit's peak level."""
    e = rms_env(x)[int(t_on * sr):int(t_end * sr)]
    above = np.nonzero(e > e[:int(0.05 * sr)].max() * 10 ** (-drop_db / 20))[0]
    return (above[-1] + 1) / sr if len(above) else 0.0


def attack_db(y, x, t_on, win_ms=15.0, sr=SR):
    """Peak of the first 15 ms after the onset, result against reference, in dB."""
    i = int(t_on * sr); n = int(sr * win_ms / 1000)
    return db(np.max(np.abs(y[i:i + n]))) - db(np.max(np.abs(x[i:i + n])))


def flatness_db(x, t0, t1, sr=SR, N=1024, lo=200.0, hi=8000.0, fine=False):
    """Mean spectral flatness (dB, 0 = white, very negative = tonal) of the frames between t0 and t1, 200 Hz to 8 kHz,
    on a 1/6 octave smoothed spectrum so a few missing lines do not dominate."""
    w = np.hanning(N); i0, i1 = int(t0 * sr), int(t1 * sr); out = []
    f = np.fft.rfftfreq(N, 1 / sr); grid = np.geomspace(lo, hi, 33)
    for i in range(i0, max(i0 + 1, i1 - N), N // 4):
        seg = x[i:i + N]
        if len(seg) < N:
            break
        p = np.abs(np.fft.rfft(seg * w)) ** 2
        b = p[(f >= lo) & (f < hi)] if fine else np.array([p[(f >= a) & (f < c)].mean() if np.any((f >= a) & (f < c)) else 0.0 for a, c in zip(grid[:-1], grid[1:])])
        b = b[b > 0]
        out.append(10 * np.log10(np.exp(np.mean(np.log(b + 1e-30))) / (np.mean(b) + 1e-30)))
    return float(np.mean(out)) if out else float('nan')


def pre_echo_db(y, x, t_on, sr=SR):
    """RMS level of the result in the 30 ms before an onset, against the hit's peak in the source."""
    a, b = int((t_on - 0.030) * sr), int((t_on - 0.002) * sr)
    return db(np.sqrt(np.mean(y[a:b] ** 2))) - db(np.max(np.abs(x[b:b + int(0.03 * sr)])))


def splatter_db(y, f_hp=800.0, ref=0.5, t0=0.15, sr=SR):
    """Clicks: the peak of everything above 800 Hz, against the low sine's peak, after the sine's own start."""
    h = signal.sosfilt(signal.butter(4, f_hp, 'high', fs=sr, output='sos'), y)
    return float(db(np.max(np.abs(h[int(t0 * sr):]))) - db(ref))


def spread_ms(h, frac=0.99, sr=SR):
    """The shortest stretch of an impulse response that holds 'frac' of its energy."""
    c = np.cumsum(h * h); c /= c[-1]
    return float((np.searchsorted(c, 0.5 + frac / 2) - np.searchsorted(c, 0.5 - frac / 2)) / sr * 1000)


def onset_stats(ON, fs, true_times, K_active=None, pre=0.012, post=0.030):
    """ON [K, n] flags. Returns (hits found / hits, false onsets per band per second).
    A hit counts as found when at least 3 bands fire around it; an onset is false when no true hit is near."""
    K, n = ON.shape; t = np.arange(n) / fs
    near = np.zeros(n, bool)
    found = 0
    for tt in true_times:
        m = (t >= tt - pre) & (t <= tt + post); near |= m
        if np.sum(ON[:, m].any(axis=1)) >= 3:
            found += 1
    false = ON[:, ~near].sum()
    return found / max(1, len(true_times)), false / (K * n / fs)
