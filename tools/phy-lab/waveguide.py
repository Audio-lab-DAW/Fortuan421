"""Filament lab prototype (task PHY1): digital waveguide string and tube, one voice, stereo.
Run: python3 tools/phy-lab/waveguide.py   (checks tuning and stiff-string partials, prints reference numbers)"""
import numpy as np
from scipy.optimize import brentq, minimize_scalar

FS = 48000.0
DEFAULT = dict(body='String', loss=4.0, bright=60.0, stiff=0.0, len='Real', nonlin=0.0, symp=-90.0,
               syset='Fifths', bodyr='None', exc='Pluck', hard=50.0, bpres=50.0, bspd=50.0, noise=-90.0,
               strike=23.0, pick=20.0, pwid=50.0)
M_DISP = 8   # all-pass stages in the loop when Stiffness > 0

def B_of(stiff): return 0.003 * (stiff / 100.0) ** 2               # inharmonicity coefficient, 0 .. 0.003
def M_of(stiff): return 32 if stiff > 0 else 0                       # all-pass stages in the loop
def cutoff_c(bright): return 0.85 * (1 - bright / 100.0)        # loop low pass pole

# ----------------------------------------------------------------- loop design
def h_ap(a, w): return (a + np.exp(-1j * w)) / (1 + a * np.exp(-1j * w))
def tau_disp(a, w, M=M_DISP): return -M * np.angle(h_ap(a, w)) / w
def h_lp(c, w): return (1 - c) / (1 - c * np.exp(-1j * w))
def tau_lp(c, w): return -np.angle(h_lp(c, w)) / w
def tau_frac(eta, w): return -np.angle(h_ap(eta, w)) / w     # the tuning all-pass: same first-order form

def partials(Dint, a, c, eta, f0, nmax, fs=FS, M=M_DISP):
    """Loop resonances from w * (Dint + tau_ap + tau_lp + tau_disp) = 2 pi n (the two end inversions cancel)."""
    out = []
    for n in range(1, nmax + 1):
        g = lambda w: w * (Dint + tau_frac(eta, w) + tau_lp(c, w) + (tau_disp(a, w, M) if a is not None else 0.0)) - 2 * np.pi * n
        grid = np.linspace(2 * np.pi * f0 * n / fs * 0.3, min(np.pi * 0.999, 2 * np.pi * f0 * n / fs * 3.0), 400)
        gv = np.array([g(x) for x in grid]); k = np.nonzero(gv[:-1] * gv[1:] <= 0)[0]
        if len(k) == 0: out.append(np.nan); continue
        out.append(brentq(g, grid[k[0]], grid[k[0] + 1]) * fs / (2 * np.pi))
    return np.array(out)

def design_string(f0, p, fs=FS):
    M = M_of(p['stiff'])
    """-> dict: Dint (integer samples of the two delay lines in total), eta, a (or None), c, g (loop gain), cents error report."""
    B = B_of(p['stiff']); c = cutoff_c(p['bright']); w0 = 2 * np.pi * f0 / fs
    nmax = int(min(30, 0.4 * fs / f0))
    a = None
    if B > 0:
        target = f0 * np.arange(1, nmax + 1) * np.sqrt(1 + B * np.arange(1, nmax + 1) ** 2)
        def err(av):
            Dreq = fs / f0 - tau_lp(c, w0) - tau_disp(av, w0, M)
            Di = int(np.floor(Dreq - 0.5)); d = Dreq - Di
            eta = solve_eta(d, w0)
            pr = partials(Di, av, c, eta, f0, nmax, fs, M)
            e = 1200 * np.log2(pr[1:] / target[1:]); return float(np.sum(np.nan_to_num(e, nan=1e4) ** 2))
        r = minimize_scalar(err, bounds=(-0.98, -0.001), method='bounded', options=dict(xatol=1e-4))
        a = r.x
    Dreq = fs / f0 - tau_lp(c, w0) - (tau_disp(a, w0, M) if a is not None else 0.0)
    Di = int(np.floor(Dreq - 0.5)); eta = solve_eta(Dreq - Di, w0)
    # loop gain: |loop| at f0 = 10^(-3 / (T60 f0)), the low pass part included
    want = 10 ** (-3.0 / (p['loss'] * f0)); g = min(1.0, want / abs(h_lp(c, w0)))
    return dict(Dint=Di, eta=eta, a=a, c=c, g=g, B=B, M=M)

def solve_eta(d, w0):
    """Tuning all-pass coefficient with phase delay exactly d samples at w0 (d in 0.5..1.5)."""
    return brentq(lambda e: tau_frac(e, w0) - d, -0.45, 0.6)

# ----------------------------------------------------------------- exciters
def mallet(hard, fs=FS):
    w = 8e-3 * 0.02 ** (hard / 100.0); n = max(2, int(round(w * fs)))
    k = np.arange(n); e = 1 - np.cos(2 * np.pi * k / n); return e / np.sqrt((e * e).sum())

def pluck_burst(hard, fs=FS, seed=0):
    rng = np.random.default_rng(seed); n = int(fs * 0.003)
    e = rng.standard_normal(n) * np.hanning(n); fc = 1500 * 8 ** (hard / 100.0); a = 1 - np.exp(-2 * np.pi * fc / fs); z = 0.0
    for i in range(n): z += a * (e[i] - z); e[i] = z
    return e / (np.sqrt((e * e).sum()) + 1e-9)

def bow_table(v, pres):
    slope = 5.0 - 4.0 * pres; s = abs((v + 0.0) * slope) + 0.75
    return min(1.0, s ** -4.0)

# ----------------------------------------------------------------- bodies (output resonators: freq Hz, Q, gain)
BODIES = {
    'None': [],
    'Guitar': [(98, 8, 0.8), (205, 10, 0.7), (410, 12, 0.5), (1100, 14, 0.3)],
    'Violin': [(280, 14, 0.7), (450, 12, 0.6), (530, 14, 0.5), (700, 16, 0.4), (1500, 18, 0.25)],
    'Sitar bridge': [(160, 9, 0.5), (330, 12, 0.5), (760, 16, 0.4), (1800, 20, 0.3)],
    'Box': [(180, 8, 0.8), (330, 9, 0.6), (570, 10, 0.5)],
}
def body_filter(x, name, fs=FS):
    parts = BODIES.get(name, [])
    if not parts: return x
    y = x.copy()
    for f, Q, g in parts:
        w = 2 * np.pi * f / fs; al = np.sin(w) / (2 * Q); b = np.array([al, 0, -al]); a = np.array([1 + al, -2 * np.cos(w), 1 - al])
        from scipy.signal import lfilter
        y = y + g * 2.0 * lfilter(b / a[0], a / a[0], x)
    return y

# ----------------------------------------------------------------- string voice
def fold(x):
    """Length folding: a position scaled by the Length factor is reflected back into 0..1."""
    x = x % 2.0
    return 2.0 - x if x > 1.0 else x

def sympathetic_freqs(f0, syset, key_root=None):
    if syset == 'Octaves':  return [f0 * 2, f0 / 2, f0 * 4, f0 / 4, f0 * 8, f0 * 1.0007]
    if syset == 'Fifths':   return [f0 * 1.5, f0 * 3, f0 * 0.75, f0 * 2, f0 * 4.5, f0 * 6]
    if syset == 'Chord':    return [f0 * 1.25, f0 * 1.5, f0 * 2, f0 * 2.5, f0 * 3, f0 * 4]
    r = key_root if key_root else f0       # Song key: root, third, fifth of the key, folded to the octave above f0, then +1 octave
    base = [x * 2 ** np.ceil(np.log2(f0 / x)) for x in (r, r * 2 ** (4 / 12), r * 2 ** (7 / 12))]
    return base + [x * 2 for x in base]

class Loop:
    """Plain delay loop (the sympathetic strings): integer delay, tuning all-pass, 1-pole low pass, loss to T60."""
    def __init__(self, f, t60=8.0, c=0.2, fs=FS):
        w0 = 2 * np.pi * f / fs; req = fs / f - tau_lp(c, w0)
        self.D = int(np.floor(req - 0.5)); self.eta = solve_eta(req - self.D, w0)
        self.g = min(1.0, 10 ** (-3.0 / (t60 * f)) / abs(h_lp(c, w0))); self.c = c
        self.buf = np.zeros(self.D); self.i = 0; self.lp = 0.0; self.ax = 0.0; self.ay = 0.0
    def tick(self, x):
        y = self.buf[self.i]
        self.lp = (1 - self.c) * y + self.c * self.lp
        t = self.g * self.lp; ya = self.eta * t + self.ax - self.eta * self.ay; self.ax = t; self.ay = ya
        self.buf[self.i] = ya + x; self.i = (self.i + 1) % self.D
        return y

def render_string(p=None, f0=220.0, dur=3.0, vel=1.0, fs=FS, hold=None, seed=1, key_root=None, audio=None):
    q = dict(DEFAULT); q.update(p or {}); p = q
    d = design_string(f0, p, fs)
    Dint = d['Dint']; L = 1.0 if p['len'] == 'Real' else float(p['len'])
    s = float(np.clip(fold(p['strike'] / 100.0 * L), 0.02, 0.98))
    nb = max(2, int(round(Dint * (1 - s)))) ; nn = max(2, Dint - nb)
    bb = np.zeros(nb + 40); nbw = len(bb); wb = 0; bn = np.zeros(nn); inn = 0     # bridge buffer is longer for the Tension mod read
    n = int(dur * fs); out_b = np.zeros(n)
    c = d['c']; g = d['g']; eta = d['eta']; a = d['a']; M = d['M']
    lpz = 0.0; apx = 0.0; apy = 0.0; dxs = np.zeros(max(M, 1)); dy = np.zeros(max(M, 1))
    rng = np.random.default_rng(seed); ng = 10 ** (p['noise'] / 20.0) * 0.05 if p['noise'] > -89 else 0.0
    ex = mallet(p['hard'], fs) * vel if p['exc'] == 'Mallet' else (pluck_burst(p['hard'], fs, seed) * vel if p['exc'] == 'Pluck' else np.zeros(0))
    bow = p['exc'] == 'Bow'; bv = 0.05 + 0.4 * p['bspd'] / 100.0; bp = 0.1 + 0.8 * p['bpres'] / 100.0
    tw = p['nonlin'] / 100.0 * 0.05; en = 0.0; ea = 1 - np.exp(-1 / (0.03 * fs)); E0 = 0.002
    sitar = p['bodyr'] == 'Sitar bridge'
    sy = []
    if p['symp'] > -89:
        sy = [Loop(f, 8.0, 0.2, fs) for f in sympathetic_freqs(f0, p['syset'], key_root) if 0 < f < 0.4 * fs]
    sg = 10 ** (p['symp'] / 20.0)
    sym_out = np.zeros(n)
    for i in range(n):
        shift = 0.0
        if tw > 0:
            dP = tw * en / (en + E0); shift = nb * (1 - 1 / (1 + dP))
        # read the bridge delay: nb - shift samples back, linear interpolation
        rd = nb - 1 - shift; ri = int(np.floor(rd)); fr = rd - ri
        yb = (1 - fr) * bb[(wb - ri) % nbw] + fr * bb[(wb - ri - 1) % nbw]
        yn = bn[inn]
        lpz = (1 - c) * yb + c * lpz
        v = g * lpz
        if sitar and v > 0.04: v = 0.04 + 0.3 * (v - 0.04)      # jawari: the curved bridge limits one side
        t = v
        if a is not None:
            for k in range(M):
                y = a * t + dxs[k] - a * dy[k]; dxs[k] = t; dy[k] = y; t = y
        y_ap = eta * t + apx - eta * apy; apx = t; apy = y_ap
        bridge_refl = -y_ap; nut_refl = -yn
        if bow:
            dv = bv * (1 if (hold is None or i < hold * fs) else 0) - (bridge_refl + nut_refl)
            newv = dv * bow_table(dv, bp) * 0.25
        else:
            newv = (ex[i] if i < len(ex) else 0.0)
        if audio is not None and p['exc'] == 'Audio': newv = audio[i] if i < len(audio) else 0.0
        if ng: newv += ng * rng.standard_normal()
        bn[inn] = bridge_refl + newv; inn = (inn + 1) % nn
        wb = (wb + 1) % nbw; bb[wb] = nut_refl + newv
        out_b[i] = yb; en += ea * (yb * yb - en)
        if sy:
            so = 0.0
            for lp_ in sy: so += lp_.tick(sg * yb)
            sym_out[i] = so
    # pick-ups: two combs of the bridge signal, position folded by Length
    w = 0.4 * p['pwid'] / 100.0; pk = p['pick'] / 100.0
    outs = []
    tot = out_b + sym_out
    for pos in (pk - w / 2, pk + w / 2):
        D = max(1, int(round(float(np.clip(fold(max(pos, 0.0) * L), 0.02, 0.98)) * Dint)))
        o = tot.copy(); o[D:] -= tot[:-D]; outs.append(o * 0.7)
    res = np.stack(outs)
    res = np.stack([body_filter(r, p['bodyr'], fs) for r in res])
    hp = 0.0005; z = np.zeros(2)
    for i in range(n):
        z += hp * (res[:, i] - z); res[:, i] -= z
    return res, d

# ----------------------------------------------------------------- tubes
def breath_env(n, bp, hold, fs=FS):
    t = np.arange(n) / fs; att = np.clip(t / 0.04, 0, 1)
    h = (hold if hold is not None else n / fs)
    rel = np.clip(1 - (t - h) / 0.05, 0, 1)
    return bp * att * rel

TUBE_CAL = {'reed': 1.1, 'jet': 1.15}    # delay corrections in samples, set by tune_tubes()

def render_tube(p=None, f0=220.0, dur=3.0, vel=1.0, fs=FS, hold=None, seed=1, audio=None, key_root=None):
    q = dict(DEFAULT); q.update(p or {}); p = q
    n = int(dur * fs); rng = np.random.default_rng(seed); out = np.zeros(n)
    bp = (0.25 + 0.55 * p['bpres'] / 100.0) * vel
    env = breath_env(n, bp, hold, fs)
    nz = 10 ** (p['noise'] / 20.0) if p['noise'] > -89 else 0.0
    nz = max(nz, 0.01)
    c = 0.6 * (1 - p['bright'] / 100.0) + 0.05
    rend = min(0.995, 10 ** (-3.0 / (p['loss'] * f0 * 2)))
    if p['body'] == 'Tube (reed)':
        D = fs / f0 / 2 - 1.5 + TUBE_CAL['reed']                  # half period (closed-open bore, one inversion)
        Di = int(np.floor(D)); fr = D - Di; buf = np.zeros(Di + 2); w = 0; lp = 0.0
        slope = -(0.2 + 0.3 * p['hard'] / 100.0)
        for i in range(n):
            ri = Di; yd = (1 - fr) * buf[(w - ri) % len(buf)] + fr * buf[(w - ri - 1) % len(buf)]
            lp = (1 - c) * yd + c * lp
            br = env[i] * (1 + nz * rng.standard_normal() * 0.3)
            pd = -rend * lp - br
            rt = min(1.0, max(-1.0, 0.7 + slope * pd))
            buf[w] = br + pd * rt; w = (w + 1) % len(buf)
            out[i] = yd
    else:
        # open-open bore with a jet: a full-period loop (no inversion, all harmonics) closed by a saturating jet curve.
        # Small-signal loop gain = rend (1 + 3 breath) > 1 starts the tone from the turbulence noise; tanh limits it.
        D = fs / f0 - 1.5 + TUBE_CAL['jet']
        Di = int(np.floor(D)); fr = D - Di; buf = np.zeros(Di + 2); w = 0; lp = 0.0
        drive = 1.0 + 3.0 * p['hard'] / 100.0
        for i in range(n):
            yd = (1 - fr) * buf[(w - Di) % len(buf)] + fr * buf[(w - Di - 1) % len(buf)]
            lp = (1 - c) * yd + c * lp
            br = env[i]
            gl = rend * (0.92 + 0.6 * min(1.0, br / 0.5))                # < 1 without breath, > 1 with it
            u = gl * lp + 0.08 * br * nz * rng.standard_normal()
            buf[w] = np.tanh(u * drive) / drive * 1.0; w = (w + 1) % len(buf)
            out[i] = yd
    o = out * 1.0
    wd = 0.4 * p['pwid'] / 100.0
    res = np.stack([o, o])
    res = np.stack([body_filter(r, p['bodyr'], fs) for r in res])
    z = np.zeros(2)
    for i in range(n):
        z += 0.0005 * (res[:, i] - z); res[:, i] -= z
    return res, dict(D=D)

def render(p=None, **k):
    q = dict(DEFAULT); q.update(p or {})
    return render_tube(q, **k) if q['body'].startswith('Tube') else render_string(q, **k)

def ac_pitch(z, f0, fs=FS):
    z = z - z.mean(); r = np.correlate(z, z, 'full')[len(z) - 1:]
    lo = int(fs / (f0 * 1.4)); hi = int(fs / (f0 * 0.7)); k = lo + np.argmax(r[lo:hi])
    a, b, c = r[k - 1], r[k], r[k + 1]; k = k + 0.5 * (a - c) / (a - 2 * b + c); return fs / k

def selftest():
    cents = lambda f, f0: round(1200 * np.log2(f / f0), 2)
    d = design_string(220.0, DEFAULT); print('default 220 Hz', {k: float(v) if v is not None else None for k, v in d.items()})
    for f0 in (82.4, 220.0, 440.0, 1318.5):
        y, _ = render_string(dict(loss=8, bright=90), f0=f0, dur=0.6); print('string pitch', f0, cents(ac_pitch(y[0][4000:8096], f0), f0), 'cents')
    for loss in (1.0, 4.0):
        y, _ = render_string(dict(loss=loss, bright=100, pick=50, pwid=0), f0=220, dur=loss * 1.3 + 0.5)
        e = np.sqrt(np.convolve(y[0] ** 2, np.ones(2400) / 2400, 'same')); i0 = int(0.05 * FS); i1 = int(loss * 0.6 * FS)
        print('Sustain', loss, 'measured T60', round(-60 / np.polyfit(np.arange(i0, i1) / FS, 20 * np.log10(e[i0:i1] + 1e-12), 1)[0], 2))
    d = design_string(110.0, dict(DEFAULT, stiff=60)); n = np.arange(1, 13)
    pr = partials(d['Dint'], d['a'], d['c'], d['eta'], 110.0, 12, FS, d['M']); print('stiff 60, 110 Hz', {k: round(float(v), 5) for k, v in d.items()}); print(np.round(pr, 2))
    for tag, pp in (('reed', dict(body='Tube (reed)', exc='Breath', hard=50, bpres=60)), ('jet', dict(body='Tube (jet)', exc='Breath', hard=50, bpres=60, loss=2))):
        print(tag, [cents(ac_pitch(render(pp, f0=f0, dur=1.5, hold=1.1)[0][0][int(0.4 * FS):int(0.4 * FS) + 16384], f0), f0) for f0 in (110.0, 220.0, 440.0, 880.0)])
    on = render_string(dict(symp=-20, syset='Fifths', loss=1.0), f0=220, dur=3.0)[0]; off = render_string(dict(symp=-90, loss=1.0), f0=220, dur=3.0)[0]
    print('sympathetic rms 2..3 s: off', float(np.sqrt((off[0][96000:144000] ** 2).mean())), 'on', round(float(np.sqrt((on[0][96000:144000] ** 2).mean())), 5))
    y, _ = render_string(dict(nonlin=100, loss=3, hard=100), f0=220, dur=1.5)
    print('Tension mod 100: pitch cents at 0.03 0.15 0.4 s', [cents(ac_pitch(y[0][int(t * FS):int(t * FS) + 4096], 220), 220) for t in (0.03, 0.15, 0.4)])

if __name__ == '__main__':
    selftest()
