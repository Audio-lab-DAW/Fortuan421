"""Prism lab prototype (task PHY1). Dispersion effect: a chain of 2nd-order all-pass sections.
Run: python3 tools/phy-lab/prism.py   (self-test, prints the reference numbers of docs/physical-dsp.md)
Only numpy and scipy. Every formula here is the one PHY2 implements."""
import numpy as np
from scipy.signal import sosfilt, butter

FS = 48000.0
BLOCK = 32  # coefficient update and feedback delay, in samples
DEFAULT = dict(amt=32, pitch=800.0, spread=50.0, dir='Down', fb=0.0, tone=8000.0, sync='Off',
               sdepth=2.0, band='All', xlo=150.0, xhi=3000.0, trans=0.0, mix=100.0)
SYNC = {'1/16': 0.0625, '1/8': 0.125, '1/4': 0.25, '1/2': 0.5, '1': 1.0, '2': 2.0, '4': 4.0}  # bars
CFAC = 1.0   # section bandwidth = CFAC x local section spacing (tuned in selftest)

def octaves(spread):  # width of the smeared band
    return max(0.25, 8.0 * spread / 100.0)

def sections(p, fs=FS, scale=1.0):
    """Centre frequencies (Hz), pole radii. scale multiplies every frequency (Sweep)."""
    K = int(round(p['amt'] / 2.0))
    if K <= 0:
        return np.zeros(0), np.zeros(0)
    w = octaves(p['spread'])
    f1 = p['pitch'] * scale * 2 ** (-w / 2); f2 = p['pitch'] * scale * 2 ** (w / 2)
    fmax = 0.45 * fs
    if f2 > fmax:
        f1 *= fmax / f2; f2 = fmax
    f1 = max(f1, 20.0)
    if f2 < f1 * 1.19:
        f2 = f1 * 1.19
    u = (np.arange(K) + 0.5) / K
    if p['dir'] == 'Down':   # density ~ 1/f -> group delay ~ 1/f: highs first
        f = f1 * (f2 / f1) ** u
        df = f * np.log(f2 / f1) / K
    else:                    # density ~ f -> group delay ~ f: lows first
        f = np.sqrt(f1 ** 2 + u * (f2 ** 2 - f1 ** 2))
        df = (f2 ** 2 - f1 ** 2) / (2 * K * f)
    omr = np.clip(CFAC * 2 * np.pi * df / fs, 2e-4, 0.9)   # 1 - r
    return f, 1.0 - omr

def to_sos(f, r, fs=FS):
    th = 2 * np.pi * f / fs
    a1 = -2 * r * np.cos(th); a2 = r * r
    return np.stack([a2, a1, np.ones_like(a1), np.ones_like(a1), a1, a2], axis=1)

def group_delay_s(f, r, freqs, fs=FS):
    """Analytic group delay in seconds at freqs (Hz)."""
    w = 2 * np.pi * np.asarray(freqs)[:, None] / fs; th = 2 * np.pi * f[None, :] / fs
    rr = r[None, :]; g = 1 - rr * rr
    tau = g / (1 + rr * rr - 2 * rr * np.cos(w - th)) + g / (1 + rr * rr - 2 * rr * np.cos(w + th))
    return tau.sum(axis=1) / fs

def target_delay_s(p, freqs):
    """The smooth target n(f) (sections per Hz) the placement aims at."""
    K = int(round(p['amt'] / 2.0)); w = octaves(p['spread'])
    f1 = p['pitch'] * 2 ** (-w / 2); f2 = p['pitch'] * 2 ** (w / 2); fr = np.asarray(freqs, float)
    n = K / (fr * np.log(f2 / f1)) if p['dir'] == 'Down' else 2 * K * fr / (f2 ** 2 - f1 ** 2)
    return np.where((fr >= f1) & (fr <= f2), n, 0.0)

def report_curve(p, fs=FS):
    """32 points for the display: log spaced 30 Hz..16 kHz, delay in ms."""
    f, r = sections(p, fs); fr = 30 * (16000 / 30) ** (np.arange(32) / 31)
    return fr, 1000 * group_delay_s(f, r, fr, fs)

def lr4(fc, kind, fs=FS):
    return butter(2, fc / (fs / 2), kind, output='sos')  # 2nd-order Butterworth, applied twice = LR4

def lr(x, fc, kind, fs=FS):
    s = lr4(fc, kind, fs); return sosfilt(s, sosfilt(s, x))

def band_part(x, p, fs=FS):
    b = p['band']
    if b == 'All': return x
    if b == 'Lo': return lr(x, p['xlo'], 'low', fs)
    hp = lr(x, p['xlo'], 'high', fs)
    if b == 'Mid': return lr(hp, p['xhi'], 'low', fs)
    return lr(x, p['xhi'], 'high', fs)   # 'Hi': everything above xhi (the xlo cut is below it)

def transient_gain(x, fs=FS):
    """0..1: 1 on attacks. fast/slow envelope ratio, release 8 ms."""
    ax = np.abs(x); out = np.zeros_like(x); fast = slow = 0.0; g = 0.0
    af = 1 - np.exp(-1 / (0.0003 * fs)); asl = 1 - np.exp(-1 / (0.030 * fs)); rl = np.exp(-1 / (0.008 * fs))
    for i, v in enumerate(ax):
        fast += af * (v - fast); slow += asl * (v - slow)
        t = (fast / (slow + 1e-6) - 1.3) / 1.2
        t = 0.0 if t < 0 else (1.0 if t > 1 else t * t * (3 - 2 * t))
        g = t if t > g else g * rl
        out[i] = g
    return out

def process(x, p=None, fs=FS, note_len_s=None, tempo=120.0):
    """Mono render of the whole effect. x float array."""
    q = dict(DEFAULT); q.update(p or {}); p = q
    x = np.asarray(x, float); n = len(x)
    bandx = band_part(x, p, fs)
    rest = x - bandx
    if p['trans'] > 0:
        g = transient_gain(bandx, fs); t = p['trans'] / 100.0
        gate = 1 - t + t * g; chain_in = bandx * gate; rest = rest + bandx * (1 - gate)
    else:
        chain_in = bandx
    fb = p['fb'] / 100.0
    lp_a = 1 - np.exp(-2 * np.pi * p['tone'] / fs)
    out = np.zeros(n); fbbuf = np.zeros(n + BLOCK); lpz = 0.0
    K = int(round(p['amt'] / 2.0)); zi = np.zeros((max(K, 1), 2))
    sweep_len = None
    if p['sync'] != 'Off':
        sweep_len = SYNC[p['sync']] * 4 * 60.0 / tempo * fs   # note value in bars -> samples
    sos = None; static = sweep_len is None
    if static and K:
        f, r = sections(p, fs); sos = to_sos(f, r, fs)
    for s in range(0, n, BLOCK):
        e = min(n, s + BLOCK)
        if not static:
            ph = min((s % sweep_len) / sweep_len, 1.0)
            f, r = sections(p, fs, scale=2 ** (-p['sdepth'] * ph)); new = to_sos(f, r, fs)
            sos = new
        v = chain_in[s:e] + fb * fbbuf[s:e]
        if K:
            w, zi = sosfilt(sos, v, zi=zi)
        else:
            w = v
        out[s:e] = w
        for i in range(s, e):      # tone low pass on the wet signal, delayed one block into the loop
            lpz += lp_a * (w[i - s] - lpz); fbbuf[i + BLOCK] = lpz
    wet = out + rest
    m = p['mix'] / 100.0
    return (1 - m) * x + m * wet

def selftest():
    import json
    P = dict(DEFAULT)
    # 1. all-pass: analytic vs numeric group delay, flat magnitude
    f, r = sections(P); sos = to_sos(f, r)
    from scipy.signal import sosfreqz
    fr = np.array([100, 200, 400, 800, 1600, 3200, 6400.0])
    wq, H = sosfreqz(sos, worN=2 * np.pi * fr / FS)
    ph = np.unwrap(np.angle(sosfreqz(sos, worN=2 * np.pi * np.linspace(5, 12000, 200000) / FS)[1]))
    fgrid = np.linspace(5, 12000, 200000)
    num = -np.gradient(ph, 2 * np.pi * fgrid / FS) / FS
    an = group_delay_s(f, r, fgrid)
    i = (fgrid > 150) & (fgrid < 8000)
    print('magnitude max dev from 1:', np.abs(np.abs(H) - 1).max())
    print('group delay analytic vs numeric max abs err (ms):', 1000 * np.abs(num[i] - an[i]).max())
    # 2. smoothness vs target
    for d in ('Down', 'Up'):
        P['dir'] = d; f, r = sections(P); fq = np.array([250, 400, 800, 1600, 2800.0])
        print(d, 'delay ms', np.round(1000 * group_delay_s(f, r, fq), 2), 'target', np.round(1000 * target_delay_s(P, fq), 2))
    P['dir'] = 'Down'
    # 3. energy: white noise
    rng = np.random.default_rng(1); nz = rng.standard_normal(48000)
    y = process(nz, P); print('noise rms ratio:', np.sqrt((y ** 2).mean() / (nz ** 2).mean()))
    # 4. exact recombination with band Lo and chain bypassed
    P2 = dict(P, band='Mid', amt=0); y2 = process(nz[:9600], P2); print('bypass recombine max err:', np.abs(y2 - nz[:9600]).max())
    # 5. click: chirp time of arrival per frequency
    imp = np.zeros(24000); imp[100] = 1; y = process(imp, P)
    print('impulse energy', (y ** 2).sum())
    return P

if __name__ == '__main__':
    selftest()
