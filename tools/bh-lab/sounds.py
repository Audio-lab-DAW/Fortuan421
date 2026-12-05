# task BH1: the test sounds of the Black Hole sound lab, all made in code (no samples).
# Every sound is mono, 44.1 kHz, float64, peak about -3 dBFS, fixed random seeds (same bytes every run).
import numpy as np
from scipy import signal

SR = 44100


def norm(x, peak_db=-3.0):
    return x * (10 ** (peak_db / 20) / (np.max(np.abs(x)) + 1e-12))


def room_ir(rt60, seed, hi_cut=6000.0, pre_ms=8.0, sr=SR):
    """A plain room: noise with an exponential fall, highs dying about twice as fast."""
    rng = np.random.default_rng(seed)
    n = int(sr * rt60 * 1.15)
    t = np.arange(n) / sr
    nz = rng.standard_normal(n)
    lo = signal.sosfilt(signal.butter(2, hi_cut / 3, 'low', fs=sr, output='sos'), nz)
    hi = nz - lo
    ir = lo * 10 ** (-3 * t / rt60) + hi * 10 ** (-3 * t / (rt60 * 0.5))
    ir = signal.sosfilt(signal.butter(2, hi_cut, 'low', fs=sr, output='sos'), ir)
    ir = signal.sosfilt(signal.butter(2, 120, 'high', fs=sr, output='sos'), ir)
    ir *= np.minimum(1.0, t / 0.004)
    ir /= np.sqrt(np.sum(ir ** 2))
    return np.concatenate([np.zeros(int(sr * pre_ms / 1000)), ir])


def add_room(dry, rt60, wet, seed, length):
    out = np.zeros(length)
    w = signal.fftconvolve(dry, room_ir(rt60, seed))[:length]
    out[:min(len(dry), length)] += dry[:length]
    out[:len(w)] += wet * w
    return out


def pad(dur=5.0, sr=SR):
    """A long evolving pad chord: 4 notes x 3 detuned voices, additive, a slowly moving low pass, slow tremolo."""
    rng = np.random.default_rng(11)
    n = int(dur * sr); t = np.arange(n) / sr
    fc = 900 * 2 ** (1.3 * np.sin(2 * np.pi * 0.13 * t + 0.6))          # 365 Hz .. 2.2 kHz
    out = np.zeros(n)
    for f0 in (146.83, 220.0, 261.63, 329.63):                           # D3 A3 C4 E4
        for det in (-7, 0, 6):
            f = f0 * 2 ** (det / 1200)
            ph0 = rng.uniform(0, 2 * np.pi)
            drift = 1 + 0.002 * np.sin(2 * np.pi * rng.uniform(0.1, 0.4) * t + ph0)
            ph = 2 * np.pi * np.cumsum(f * drift) / sr
            for h in range(1, int(9000 / f) + 1):
                a = (1 / h) / np.sqrt(1 + (h * f / fc) ** 4)
                out += a * np.sin(h * ph + ph0 * h)
    out *= 1 + 0.25 * np.sin(2 * np.pi * 0.31 * t)
    out *= np.minimum(1, t / 0.35) * np.minimum(1, (dur - t) / 0.25)
    return norm(out)


def snare_hit(sr=SR):
    rng = np.random.default_rng(5)
    n = int(0.25 * sr); t = np.arange(n) / sr
    body = np.sin(2 * np.pi * (185 * t + 30 * (1 - np.exp(-t / 0.012)) * 0.012)) * np.exp(-t / 0.045) \
        + 0.5 * np.sin(2 * np.pi * 331 * t) * np.exp(-t / 0.03)
    nz = signal.sosfilt(signal.butter(2, [900, 9000], 'band', fs=sr, output='sos'), rng.standard_normal(n))
    return body + 0.9 * nz * np.exp(-t / 0.06)


def snare_hall(dur=5.0, sr=SR):
    """A snare with a 3 s hall tail; a second hit at 2.75 s lands inside the first tail."""
    n = int(dur * sr); dry = np.zeros(n); h = snare_hit()
    for at in (0.10, 2.75):
        i = int(at * sr); dry[i:i + len(h)] += h
    return norm(add_room(dry, 3.0, 2.2, 21, n))


SNARE_ONSETS = (0.10, 2.75)


def psy_bass(dur=5.0, bpm=140.0, sr=SR):
    """A psytrance bass line: three 1/16 notes after every beat, with two resonances that keep ringing."""
    n = int(dur * sr); out = np.zeros(n); s16 = 60 / bpm / 4
    ln = int(0.30 * sr); t = np.arange(ln) / sr
    k = 0; ons = []
    while k * s16 < dur - 0.3:
        if k % 4 != 0:
            f = 55.0 if (k // 16) % 2 == 0 else 61.74
            note = np.zeros(ln)
            for h in range(1, 60):
                cut = 2.5 + 26 * np.exp(-t / 0.035)                      # filter envelope, in harmonics
                note += (1 / h) / np.sqrt(1 + (h / cut) ** 6) * np.sin(2 * np.pi * h * f * t)
            note *= np.minimum(1, t / 0.0003) * np.exp(-t / 0.09)          # the saw edge at the start is the click
            i = int(k * s16 * sr); out[i:i + ln] += note[:n - i]; ons.append(k * s16)
        k += 1
    ring = np.zeros(n)
    for fr, q, g in ((246.0, 60, 0.5), (988.0, 90, 0.35)):
        b, a = signal.iirpeak(fr, q, fs=sr)
        ring += g * signal.lfilter(b, a, out)
    out = add_room(out + ring, 0.9, 0.5, 31, n)
    return norm(out), tuple(ons)


def vocal(dur=5.0, sr=SR):
    """A vocal-like phrase: a pulse train with vibrato through three moving formants, five syllables, a little room."""
    n = int(dur * sr); t = np.arange(n) / sr
    syl = [(0.15, 0.55, 150, 'a'), (0.85, 0.5, 168, 'e'), (1.5, 0.75, 190, 'i'), (2.45, 0.6, 160, 'o'), (3.2, 1.2, 140, 'u')]
    F = {'a': (730, 1090, 2440), 'e': (530, 1840, 2480), 'i': (270, 2290, 3010), 'o': (570, 840, 2410), 'u': (300, 870, 2240)}
    f0 = np.full(n, 150.0); amp = np.zeros(n); fm = np.zeros((3, n)) + np.array(F['a'])[:, None]
    for st, ln, f, v in syl:
        i0, i1 = int(st * sr), min(n, int((st + ln) * sr)); tt = np.arange(i1 - i0) / sr
        f0[i0:i1] = f * (1 + 0.012 * np.sin(2 * np.pi * 5.5 * tt)) * (1 - 0.04 * tt / ln)
        amp[i0:i1] = np.minimum(1, tt / 0.03) * np.minimum(1, (ln - tt) / 0.12)
        fm[:, i0:n] = np.array(F[v])[:, None]
    for j in range(3):
        fm[j] = signal.sosfiltfilt(signal.butter(1, 12, 'low', fs=sr, output='sos'), fm[j])
    ph = np.cumsum(f0) / sr
    src = np.zeros(n)
    for h in range(1, 40):
        src += np.sin(2 * np.pi * h * ph) / h ** 1.1
    src = src * amp + 0.02 * np.random.default_rng(3).standard_normal(n) * amp
    out = np.zeros(n); blk = 256
    zi = [np.zeros(2) for _ in range(3)]
    for i in range(0, n, blk):
        seg = src[i:i + blk]
        for j, bw in enumerate((80, 100, 140)):
            b, a = signal.iirpeak(fm[j, i], fm[j, i] / bw, fs=sr)
            y, zi[j] = signal.lfilter(b, a, seg, zi=zi[j])
            out[i:i + blk] += y * (1.0, 0.6, 0.35)[j]
    return norm(add_room(out, 1.1, 0.45, 41, n))


def drum_loop(dur=5.0, bpm=120.0, sr=SR):
    """Kick, snare and hats with a 0.7 s room. Returns the sound and the hit times."""
    n = int(dur * sr); dry = np.zeros(n); rng = np.random.default_rng(8); s16 = 60 / bpm / 4
    tk = np.arange(int(0.3 * sr)) / sr
    kick = np.sin(2 * np.pi * (48 * tk + 110 * 0.03 * (1 - np.exp(-tk / 0.03)))) * np.exp(-tk / 0.11) * np.minimum(1, tk / 0.001)
    sn = snare_hit() * 0.7
    th = np.arange(int(0.06 * sr)) / sr
    hat = signal.sosfilt(signal.butter(2, 7000, 'high', fs=sr, output='sos'), rng.standard_normal(len(th))) * np.exp(-th / 0.012) * 0.3
    ons = []
    for k in range(int(dur / s16)):
        i = int(k * s16 * sr); s = k % 16
        def put(x, g=1.0):
            m = min(len(x), n - i); dry[i:i + m] += g * x[:m]
        hit = False
        if s in (0, 6, 8, 10): put(kick); hit = True
        if s in (4, 12): put(sn); hit = True
        if s % 2 == 0: put(hat, 1.0 if s % 4 == 2 else 0.6); hit = True
        if hit: ons.append(k * s16)
    return norm(add_room(dry, 0.7, 0.8, 51, n)), tuple(ons)


def pluck(dur=5.0, sr=SR):
    """A plucked chord with a long release, strummed twice (the second strum lands in the first one's ring)."""
    n = int(dur * sr); out = np.zeros(n)
    for st, notes in ((0.10, (110.0, 164.81, 220.0, 277.18, 329.63)), (2.6, (98.0, 146.83, 196.0, 246.94, 293.66))):
        for j, f in enumerate(notes):
            i = int((st + 0.018 * j) * sr); t = np.arange(n - i) / sr
            y = np.zeros(n - i)
            for h in range(1, int(10000 / f) + 1):
                tau = 2.2 / (1 + 0.06 * h * h * (f / 110))            # higher partials die sooner
                y += np.sin(np.pi * h * 0.23) / h * np.sin(2 * np.pi * h * f * (1 + 0.00012 * h * h) * t) * np.exp(-t / tau)
            out[i:] += y * np.minimum(1, t / 0.0015)
    return norm(add_room(out, 1.4, 0.25, 61, n))


def sine_burst(f=80.0, dur=1.2, sr=SR):
    """A steady low sine that starts at 0.1 s (for the click test)."""
    n = int(dur * sr); t = np.arange(n) / sr
    x = np.sin(2 * np.pi * f * t) * (t >= 0.1) * np.minimum(1, np.maximum(0, t - 0.1) / 0.004)
    return 0.5 * x


def noise_tail(dur=4.0, rt60=3.0, sr=SR):
    """One click into a 3 s noise tail: the false-trigger test (there is exactly one onset, at 0.1 s)."""
    n = int(dur * sr); d = np.zeros(n); d[int(0.1 * sr)] = 1.0
    return norm(add_room(d, rt60, 6.0, 71, n))
