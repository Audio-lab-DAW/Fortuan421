"""Resonant Matter lab prototype (task PHY1): modal synthesis, one voice, stereo.
Run: python3 tools/phy-lab/modal.py  (verifies the mode ratios and prints the reference numbers of docs/physical-dsp.md)"""
import numpy as np
from scipy.optimize import brentq
from scipy.special import jn_zeros, jv

FS = 48000.0
LAM = 30.0
PREF = 0.5
BOWG = 0.3
BVG = 1.0
BLOCK = 32
DEFAULT = dict(shape='Bar', modes=32, size=1.0, mat=50.0, damp=1.5, inh=0.0, bloom=0.0, mute=0.0, bright=50.0,
               free=[1, 2, 3, 4, 5, 6, 7, 8], exc='Mallet', hard=50.0, bpres=50.0, bspd=50.0, noise=-90.0,
               strike=36.0, pick=50.0, pwid=50.0)

# ---------------------------------------------------------------- mode ratios
def bar_betas(n):
    """Roots beta_n L of cos(b) cosh(b) = 1 (free-free bar), n = 1..N."""
    f = lambda b: np.cos(b) * np.cosh(b) - 1
    out = []
    for k in range(1, n + 1):
        g = (k + 0.5) * np.pi
        lo, hi = g - 0.5 * np.pi + 1e-6, g + 0.5 * np.pi - 1e-6   # guard
        if k == 1: lo, hi = 4.0, 5.5
        else:      lo, hi = g - 0.1, g + 0.1
        out.append(brentq(f, lo, hi) if k < 14 else g)   # beyond 14 the root is (k+0.5) pi to 1e-9
    return np.array(out)

def bell_ratios(n):
    base = [0.5, 1.0, 1.2, 1.5, 2.0, 2.5, 2.6667, 3.0, 4.0]
    r = list(base); x = 4.0
    while len(r) < n:
        x += 0.5; r.append(x)
    return np.array(r[:n])

def modes_of(shape, n, free=None):
    """-> ratios (relative to the shape's lowest listed mode used as 1.0 = the note), and a descriptor per mode."""
    if shape == 'Bar':
        b = bar_betas(n); return (b / b[0]) ** 2, [('bar', b[i]) for i in range(n)]
    if shape == 'Tube':
        return np.arange(1, n + 1, dtype=float), [('tube', k) for k in range(1, n + 1)]
    if shape == 'Plate':
        mn = sorted(((m * m + k * k, m, k) for m in range(1, 12) for k in range(1, 12)))[:n]
        return np.array([v[0] / 2.0 for v in mn]), [('plate', v[1], v[2]) for v in mn]
    if shape == 'Membrane':
        z = []
        for m in range(0, 12):
            for i, j in enumerate(jn_zeros(m, 8)): z.append((j, m))
        z.sort(); z = z[:n]
        return np.array([v[0] / z[0][0] for v in z]), [('memb', v[1], v[0]) for v in z]
    if shape == 'Bell':
        r = bell_ratios(n); return r / 1.0, [('cosk', k) for k in range(1, n + 1)]
    if shape == 'Glass bowl':
        r = []; d = []; k = 2
        while len(r) < n:
            v = k * (k * k - 1) / np.sqrt(k * k + 1.0) / (2 * 3 / np.sqrt(5.0))
            r += [v, v * 1.0015]; d += [('cosk', len(r) - 1), ('cosk', len(r))]; k += 1
        return np.array(r[:n]), d[:n]
    fr = np.array(free if free is not None else DEFAULT['free'], float)
    r = np.array([fr[k % 8] * 2 ** (k // 8) for k in range(n)])
    return r, [('cosk', k + 1) for k in range(n)]

def shape_gain(desc, p, theta=0.6):
    """Mode shape at position p in 0..1 (the position path of each shape is in docs/physical-dsp.md)."""
    t = desc[0]
    if t == 'tube': return np.sin(desc[1] * np.pi * p)
    if t == 'cosk': return np.cos(desc[1] * np.pi * p)
    if t == 'plate':
        x, y = p, (0.31 + 0.5 * p) % 1.0
        return np.sin(desc[1] * np.pi * x) * np.sin(desc[2] * np.pi * y)
    if t == 'memb':
        m, j = desc[1], desc[2]; return jv(m, j * p) * np.cos(m * theta)
    b = desc[1]   # bar, free-free
    E = np.exp(-b); N = 1 - E * E - 2 * E * np.sin(b); D = 1 + E * E - 2 * E * np.cos(b)
    s = D / N; om = (-2 * E * E - 2 * E * np.sin(b) + 2 * E * np.cos(b)) / N
    ex = np.exp(-b * (1 - p)) * (om / E) if E > 1e-300 else 0.0
    phi = np.cos(b * p) - s * np.sin(b * p) + 0.5 * ex + 0.5 * np.exp(-b * p) * (1 + s)
    return phi / 2.0

def verify_ratios():
    print('bar free-free  ', np.round(bar_betas(6) ** 2 / bar_betas(1)[0] ** 2, 3), '(contract said 5th = 14.77; the equation gives 13.344)')
    z = [jn_zeros(0, 2)[0], jn_zeros(1, 1)[0], jn_zeros(2, 1)[0], jn_zeros(0, 2)[1], jn_zeros(3, 1)[0], jn_zeros(1, 2)[0]]
    print('membrane       ', np.round(np.array(z) / z[0], 3))
    print('plate (m2+n2)/2', modes_of('Plate', 6)[0])
    print('bell           ', bell_ratios(6))
    print('glass bowl     ', np.round(modes_of('Glass bowl', 8)[0], 3))

# ---------------------------------------------------------------- voice
def design(p, f0, fs=FS):
    """-> f (Hz), T60 (s), gain per mode (strike, pickL, pickR)."""
    r, desc = modes_of(p['shape'], int(p['modes']), p.get('free'))
    s = p['inh'] / 100.0
    r = r ** (1 + 0.5 * s)
    f = f0 * p['size'] * r
    keep = f < 0.45 * fs
    f = f[keep]; desc = [d for d, k in zip(desc, keep) if k]; r = r[keep]
    c = 10 ** (-2.4 * p['mat'] / 100.0)                 # wood 1 .. steel 0.063 .. glass 0.004
    T = p['damp'] / (1 + c * (f / f[0]) ** 1.5)
    T = 1.0 / (1.0 / T + p['mute'] / 100.0 / 0.0115)      # Mute 100 % -> T60 about 11 ms added loss rate
    tilt = r ** ((p['bright'] - 50.0) / 50.0)
    w = 0.4 * p['pwid'] / 100.0
    pk = p['pick'] / 100.0
    pl, pr = np.clip(pk - w / 2, 0, 1), np.clip(pk + w / 2, 0, 1)
    gs = np.array([shape_gain(d, p['strike'] / 100.0) for d in desc])
    gl = np.array([shape_gain(d, pl) for d in desc]); gr = np.array([shape_gain(d, pr, theta=0.6 + 2.2) for d in desc])
    return f, T, gs * tilt, gl, gr

def mallet(hard, fs=FS):
    w = 8e-3 * 0.02 ** (hard / 100.0); n = max(2, int(round(w * fs)))
    k = np.arange(n); e = 1 - np.cos(2 * np.pi * k / n); return e / np.sqrt((e * e).sum())   # unit energy: a soft mallet is not quieter

def pluck(hard, strike, f0, fs=FS, seed=0):
    rng = np.random.default_rng(seed); n = int(fs * 0.004)
    e = rng.standard_normal(n) * np.hanning(n); fc = 2000 * 6 ** (hard / 100.0); a = 1 - np.exp(-2 * np.pi * fc / fs)
    z = 0.0
    for i in range(n): z += a * (e[i] - z); e[i] = z
    D = max(1, int(round(strike / 100.0 * fs / f0)))
    out = e.copy(); out[D:] -= e[:-D]
    return out / (np.sqrt((out * out).sum()) + 1e-9)   # unit energy like the mallet

def friction(dv, pres):
    """Bow friction: sticking at small relative speed, sliding at large; smooth, odd in dv."""
    mu_s, mu_d, v0 = 0.8, 0.3, 0.08
    return pres * (mu_d + (mu_s - mu_d) * np.exp(-abs(dv) / v0)) * np.tanh(dv / 0.01)

def render(p=None, f0=220.0, dur=3.0, vel=1.0, fs=FS, audio=None, hold=None, seed=1, return_state=False):
    q = dict(DEFAULT); q.update(p or {}); p = q
    f, T, gs, gl, gr = design(p, f0, fs)
    N = len(f); th = 2 * np.pi * f / fs; r = 10 ** (-3.0 / (T * fs)); c1 = 2 * r * np.cos(th); c2 = r * r; sn = np.sin(th)
    n = int(dur * fs); L = np.zeros(n); R = np.zeros(n); y1 = np.zeros(N); y2 = np.zeros(N)
    rng = np.random.default_rng(seed); ng = 10 ** (p['noise'] / 20.0) * 0.05 if p['noise'] > -89 else 0.0
    if p['exc'] == 'Mallet': ex = mallet(p['hard'], fs) * vel
    elif p['exc'] == 'Pluck': ex = pluck(p['hard'], p['strike'], f0, fs) * vel
    else: ex = np.zeros(0)
    bow = p['exc'] == 'Bow'; bv = 0.02 + 0.3 * p['bspd'] / 100.0; bp = 0.02 + 0.5 * p['bpres'] / 100.0
    OUT = 1.0; bl = p['bloom'] / 100.0; lam = LAM * bl; Pref = PREF; PCAP = 16.0
    dt = BLOCK / fs; flow_log = []; xprev = 0.0; hp = 0.0; hpx = 0.0
    for i in range(n):
        if bow:
            vmode = ((y1 * c1 - y2 * c2) - y1)             # approx. velocity: next - current of the modes
            vrel = bv * (1 if (hold is None or i < hold * fs) else 0) - float((vmode * gs).sum()) * BVG
            x = friction(vrel, bp) * BOWG
        else:
            x = (ex[i] if i < len(ex) else 0.0)
        if audio is not None and p['exc'] == 'Audio': x = audio[i] if i < len(audio) else 0.0
        if ng: x += ng * rng.standard_normal()
        y = c1 * y1 - c2 * y2 + sn * gs * xprev
        xprev = x; y2 = y1; y1 = y
        s = OUT * 0.3 / (np.sqrt((gs ** 2 * (gl ** 2 + gr ** 2) / 2).sum()) + 1e-3)
        outl = float((gl * y).sum()) * s; outr = float((gr * y).sum()) * s
        hp += 0.0005 * (outl - hp); L[i] = outl - hp; hpx += 0.0005 * (outr - hpx); R[i] = outr - hpx
        if (i + 1) % BLOCK == 0:
            A2 = (y1 * y1 + y2 * y2 - 2 * np.cos(th) * y1 * y2) / np.maximum(np.sin(th) ** 2, 1e-6)
            if bl > 0:
                P = A2.copy(); mv = np.zeros(N)
                for k in range(N - 1):
                    for m, wm in ((k + 1, 1.0), (k + 2, 0.5)):
                        if m < N and P[k] > 0:
                            fl = lam * wm * P[k] * P[k] / (P[k] + Pref) * dt
                            mv[k] -= fl; mv[m] += fl
                tot = np.maximum(-mv, 0)          # never take more than 40 % of a mode per block
                scale_out = np.minimum(1.0, 0.4 * P / np.maximum(tot, 1e-30))
                # recompute flows with the limit, so the books balance exactly
                mv = np.zeros(N)
                for k in range(N - 1):
                    for m, wm in ((k + 1, 1.0), (k + 2, 0.5)):
                        if m < N and P[k] > 0:
                            fl = lam * wm * P[k] * P[k] / (P[k] + Pref) * dt * scale_out[k]
                            mv[k] -= fl; mv[m] += fl
                Pn = np.maximum(P + mv, 0)
                g = np.where(P > 1e-12, np.sqrt(Pn / np.maximum(P, 1e-12)), 1.0)
                g = np.where((P <= 1e-12) & (Pn > 0), 1.0, g)
                y1 *= g; y2 *= g; flow_log.append(mv.copy())
            tot = A2.sum()
            if tot > PCAP: k = np.sqrt(PCAP / tot); y1 *= k; y2 *= k
    out = np.stack([L, R])
    return (out, f, T, flow_log) if return_state else out

if __name__ == '__main__':
    verify_ratios()
