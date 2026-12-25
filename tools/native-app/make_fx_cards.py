#!/usr/bin/env python3
"""The effect cards of the Browser: for every effect one picture of what it does and one logo.

Ilja, 24 Dec 2026: "a functional representation of what each effect does", "simple and flat", and "a logo per effect,
as if it's a company". His pick: the engineer's curve as the base (level curves, frequency curves, decay tails), and
"in and out" where that says more (the delays): grey is the sound going in, the effect's colour is what comes out,
white is the first hit, a threshold or a ceiling.

Every picture is drawn here on a 104 x 60 field and every logo on 24 x 24, as a few paths, and written to
native/app/devices/fx_cards.inc, which devices/fx_cards.cpp draws. Run after changing one:

    python3 tools/native-app/make_fx_cards.py            # writes fx_cards.inc
    python3 tools/native-app/make_fx_cards.py --sheet F  # also F.html, a sheet of all of them to look at

A layer is (stroke width or 0 = filled, colour, alpha, dashed, path). Colours of a picture: 0 the effect's colour,
1 white ink, 2 grey (the sound going in), 3 the grid. Colours of a logo: 0 the mark, 1 its second colour.
"""
import math, os, sys

W, H, BASE, TOP = 104, 60, 56, 5
RANGE = BASE - TOP
C, INK, GHOST, GRID = 0, 1, 2, 3

def n(v):
    return f"{v:.2f}".rstrip("0").rstrip(".")

def rect(x, y, w, h):
    return f"M{n(x)} {n(y)}h{n(w)}v{n(h)}h{n(-w)}Z"

def circ(x, y, r):
    return f"M{n(x - r)} {n(y)}a{n(r)} {n(r)} 0 1 0 {n(2 * r)} 0a{n(r)} {n(r)} 0 1 0 {n(-2 * r)} 0Z"

def poly(pts):
    return "".join(("L" if i else "M") + n(p[0]) + " " + n(p[1]) for i, p in enumerate(pts))

def R(x, y, w, h, col=C, a=1.0):
    return (0, col, a, 0, rect(x, y, w, max(h, 0)))

def F(d, col=C, a=1.0):
    return (0, col, a, 0, d)

def S(d, w=1.6, col=C, a=1.0, dash=0):
    return (w, col, a, dash, d)

def D(x, y, r, col=C, a=1.0):
    return (0, col, a, 0, circ(x, y, r))

def grid():
    return [S("M26.5 2V58M52 2V58M78.5 2V58M2 20.5H102M2 39.5H102", 1, GRID)]

def hline(y, col=INK, a=0.7, dash=1, w=1):
    return S(f"M2 {n(y)}H{W - 2}", w, col, a, dash)

def mid():
    return S(f"M2 30H{W - 2}", 1, GHOST)

class Rnd:
    def __init__(self, s): self.s = s
    def __call__(self):
        self.s = (self.s * 16807) % 2147483647
        return self.s / 2147483647

# ------------------------------------------------------------------------------------------------ the kinds of picture
A, B = (6, 56), (98, 4)   # the 1:1 line of a level curve: in to the right, out upwards

def lv(t, o):
    return (A[0] + (B[0] - A[0]) * t, A[1] + (B[1] - A[1]) * o)

def level(curve, wedges=(), more=()):
    out = grid() + [S(poly([A, B]), 1, GHOST)]
    for w in wedges: out.append(F(poly([lv(*p) for p in w]) + "Z", C, 0.28))
    out.append(S(poly([lv(*p) for p in curve]), 1.8))
    return out + list(more)

def freq(fn, fill=False, x0=3, x1=101, step=1.5, w=1.8, col=C, a=1.0, dash=0):
    pts = []
    x = x0
    while x <= x1 + 0.01:
        pts.append((x, min(BASE, max(3, fn(x)))))
        x += step
    out = []
    if fill: out.append(F(poly(pts) + f"L{n(x1)} {BASE}L{n(x0)} {BASE}Z", col, 0.28))
    out.append(S(poly(pts), w, col, a, dash))
    return out

LV = [0.95, 0.55, 0.3, 0.15, 0.8, 0.42, 0.22, 0.1, 1.0, 0.6, 0.33, 0.17, 0.7, 0.38]   # the sound going in: four hits
def yof(l): return BASE - l * RANGE

def bars(out):
    r = []
    for i, l in enumerate(LV):
        x, o = 3 + i * 7, out(l, i)
        r.append(R(x, yof(l), 5, l * RANGE, GHOST, 0.75))
        if o > 0: r.append(R(x, yof(o), 5, o * RANGE))
    return r

def tail(fn, x0=8, x1=100):
    up, dn = [], []
    x = x0
    while x <= x1:
        v = fn((x - x0) / (x1 - x0)) * 24
        up.append((x, 30 - v)); dn.insert(0, (x, 30 + v))
        x += 2
    return grid() + [F(poly(up + dn) + "Z", C, 0.28), S(poly(up)), S(poly(dn))]

def wave(fn, x0=4, x1=100, amp=22, cycles=2.0, w=1.8, col=C, a=1.0, step=1.0):
    pts = []
    x = x0
    while x <= x1 + 0.01:
        ph = (x - x0) / (x1 - x0) * cycles * 2 * math.pi
        pts.append((x, 30 - amp * fn(ph)))
        x += step
    return S(poly(pts), w, col, a)

def shaped(fn, cycles=2.0):   # a sine going in (grey), what the effect makes of it
    return grid() + [mid(), wave(math.sin, a=0.9, col=GHOST, w=1.2, cycles=cycles), wave(lambda p: fn(math.sin(p)), cycles=cycles)]

# notes on a grid: (start, row, length), rows of 5.4 from the bottom, time 0..96
def note(s, row, ln, col=C, a=1.0):
    return R(4 + s, 52 - row * 5.4, ln, 4, col, a)

def notes(inn, out, more=()):
    return ([S("M4 14.5H100M4 30.7H100M4 46.9H100", 1, GRID)] + [note(*q, col=GHOST, a=0.8) for q in inn]
            + [note(*q) for q in out] + list(more))

def lowpass(fc, q=1.6):
    def r(x):
        u = x / fc
        return min(1.3 if q < 3 else 1.75, 1 / math.sqrt((1 - u * u) ** 2 + (u / q) ** 2))
    return lambda x: BASE - 0.56 * RANGE * r(x)

# ------------------------------------------------------------------------------------------------ the pictures
P = {}
def pic(t):
    def reg(fn):
        P[t] = fn()
        return fn
    return reg

# Dynamics
P["comp"] = level([(0, 0), (.5, .5), (1, .62)], [[(.5, .5), (1, 1), (1, .62)]])
P["glue"] = grid() + [S(poly([A, B]), 1, GHOST)] + [
    S(f"M{A[0]} {A[1]}L{n(lv(.32, .32)[0])} {n(lv(.32, .32)[1])}Q{n(lv(.46, .46)[0])} {n(lv(.46, .46)[1])} {n(lv(.6, .5 + (e - .5) * .35)[0])} {n(lv(.6, .5 + (e - .5) * .35)[1])}L{n(lv(1, e)[0])} {n(lv(1, e)[1])}", 1.7, C, 1 - i * 0.28)
    for i, e in enumerate((.72, .6, .53))]
P["limit"] = level([(0, 0), (.66, .66), (1, .66)], [[(.66, .66), (1, 1), (1, .66)]], [hline(lv(0, .66)[1])])
P["gate"] = level([(.3, 0), (.36, .36), (1, 1)], [[(0, 0), (.36, .36), (.36, 0)]])
P["ott"] = level([(0, .26), (.38, .38), (.62, .62), (1, .74)], [[(0, 0), (.38, .38), (0, .26)], [(.62, .62), (1, 1), (1, .74)]])
P["deess"] = grid() + [S("M2 21H102", 1, GHOST)] + freq(lambda x: 21 + 29 * math.exp(-((x - 79) ** 2) / 40)) + [D(79, 50, 2.6)]
def _side():
    out = grid()
    pts = []
    for k in range(4):
        x0 = 4 + k * 24.5
        out.append(R(x0, 46, 2.4, 10, INK))
        for i in range(0, 25):
            t = i / 24
            pts.append((x0 + t * 24.5, 12 + 38 * math.exp(-t * 5)))
    out += [F(poly(pts) + f"L102 {BASE}L4 {BASE}Z", C, 0.28), S(poly(pts), 1.8)]
    return out
P["side"] = _side()
def _duck():
    out = grid()
    hits = [10, 34, 46, 80]
    for x in hits: out.append(R(x - 1.5, 34, 3, 22, GHOST, 0.9))
    def y(x): return 12 + sum(26 * math.exp(-((x - h - 5) ** 2) / 34) for h in hits)
    return out + freq(lambda x: min(y(x), 40))
P["duck"] = _duck()
P["clip"] = shaped(lambda v: max(-.55, min(.55, v))) + [hline(30 - 22 * .55), hline(30 + 22 * .55)]
def _mband():
    out = grid() + [S("M36 4V56M68 4V56", 1, INK, 0.6, 1), S("M3 14H101", 1, GHOST)]
    for x, w, d in ((5, 29, 26), (38, 28, 12), (70, 29, 34)):
        out += [R(x, 14, w, d, C, 0.28), S(f"M{x} {14 + d}h{w}", 1.8)]
    return out
P["mband"] = _mband()
def _trans():
    def env(att, sus): return lambda t: (att * math.exp(-t * 22) + sus * math.exp(-t * 3.2)) * (1 - math.exp(-t * 90))
    a, b = env(.35, .5), env(.95, .22)
    ga = [(6 + i, BASE - a(i / 92) * RANGE * 0.95) for i in range(0, 93, 2)]
    gb = [(6 + i, BASE - b(i / 92) * RANGE * 0.95) for i in range(0, 93, 1)]
    return grid() + [F(poly(ga) + f"L98 {BASE}L6 {BASE}Z", GHOST, 0.75), F(poly(gb) + f"L98 {BASE}L6 {BASE}Z", C, 0.28), S(poly(gb), 1.8)]
P["trans"] = _trans()
def _reson():
    peaks = [(22, 14, 5), (41, 20, 4), (63, 17, 5), (84, 12, 4)]
    def y(k): return lambda x: 36 - 10 * math.exp(-((x - 45) ** 2) / 2500) - k * sum(h * math.exp(-((x - c) ** 2) / (w * w)) for c, h, w in peaks)
    return grid() + freq(y(1), col=GHOST, w=1.2, step=1) + freq(y(.18), step=1)
P["reson"] = _reson()

# Delay and space
def _repeats(step, ratio, cnt, w=6, grow=0.0, fade=0.0):
    out = [R(4, TOP, 6, RANGE, INK)]
    for k in range(1, cnt):
        h, ww = ratio ** k * RANGE, w + k * grow
        out.append(R(4 + k * step - (ww - w) / 2, BASE - h, ww, h, C, 1 - k * fade))
    return out
P["delay"] = _repeats(17, .66, 6)
P["tdelay"] = _repeats(20.5, .7, 5, grow=3.2, fade=0.19) + [S("M22 11c5-5 10 5 15 0s10 5 15 0 10 5 15 0 10 5 15 0", 1.2, C, 0.7)]
def _bdelay():
    out, arcs, x, gap, h = [R(4, TOP, 6, RANGE, INK)], "", 7.0, 30.0, 0.72
    for k in range(7):
        x2 = x + gap
        arcs += f"M{n(x)} {BASE - 1}Q{n((x + x2) / 2)} {n(BASE - h * RANGE * 1.9)} {n(x2)} {BASE - 1}"
        out.append(R(x2 - 2.5, yof(h), 5, h * RANGE))
        x, gap, h = x2, gap * 0.68, h * 0.72
    return [S(arcs, 1, INK, 0.55, 2)] + out
P["bdelay"] = _bdelay()
def _etape():
    out = [R(4, TOP, 6, RANGE, INK)]
    for k in range(1, 6):
        h, x = .74 ** k * RANGE, 4 + k * 17
        out.append(F(f"M{n(x - 3)} {BASE}C{n(x - 3)} {n(BASE - h * 1.33)} {n(x + 9)} {n(BASE - h * 1.33)} {n(x + 9)} {BASE}Z", C, 1 - k * 0.1))
    return out + [S("M18 8a4 4 0 1 0 0.1 0M34 8a4 4 0 1 0 0.1 0M18 16h16", 1.2, C, 0.7)]
P["etape"] = _etape()
P["reverb"] = tail(lambda t: math.exp(-t * 7), 8, 80)
P["hall"] = tail(lambda t: 0.9 * (t * 3.2) * math.exp(1 - t * 3.2))
def _conv():
    r, d = Rnd(11), ""
    x = 8.0
    while x < 101:
        v = 24 * math.exp(-(x - 8) / 30) * (0.3 + 0.7 * r())
        d += f"M{n(x)} {n(30 - v)}V{n(30 + v * (0.5 + 0.5 * r()))}"
        x += 2.2
    return grid() + [mid(), S(d, 1.2)]
P["conv"] = _conv()
def _kstone():
    out = grid() + [R(4, TOP, 5, RANGE, INK)]
    for i, y in enumerate((12, 23, 34, 45)):
        ln = (88, 70, 92, 60)[i]
        for k in range(4): out.append(R(12 + k * ln / 4, y, ln / 4, 3.4, C, 1 - k * 0.24))
    return out
P["kstone"] = _kstone()
def _blur():
    out, r = [R(4, TOP, 5, RANGE, INK)], Rnd(5)
    for i in range(9):
        y, x = 7 + i * 5.4, 13 + r() * 16
        out.append(R(x, y, 40 + r() * 46 - (x - 13), 3, C, 0.35 + 0.6 * r()))
    return out
P["blur"] = _blur()
def _clouds():
    out, r = [], Rnd(23)
    for i in range(46):
        x, y, s = 5 + r() * 94, 30 + (r() - .5) * 46 * (0.55 + 0.45 * r()), 0.9 + r() * 2.2
        out.append(D(x, y, s, C, 0.35 + 0.65 * r()))
    return out
P["clouds"] = _clouds()
def _tstop():
    pts, ph, x = [], 0.0, 4.0
    while x <= 100:
        t = (x - 4) / 96
        ph += 1.05 * (1 - t) ** 1.6
        pts.append((x, 30 - 21 * (1 - t * 0.25) * math.sin(ph)))
        x += 0.8
    return grid() + [mid(), S(poly(pts), 1.8), R(96, 22, 4, 16, INK)]
P["tstop"] = _tstop()
def _vdelay():
    out, r = grid() + [D(10, 30, 3.2, INK)], Rnd(9)
    for i in range(9):
        a, d = (r() - .5) * 2.0, 22 + r() * 66
        x, y = 10 + d * math.cos(a), 30 + d * math.sin(a) * 0.9
        out += [S(f"M10 30L{n(x)} {n(y)}", 1, C, 0.35), D(x, y, 1.4 + 2.2 * (1 - d / 90), C, 0.5 + 0.5 * (1 - d / 90))]
    return out
P["vdelay"] = _vdelay()
P["bhole"] = grid() + [S("M8 30a44 9 0 1 0 88 0a44 9 0 1 0 -88 0M22 30a30 5.5 0 1 0 60 0a30 5.5 0 1 0 -60 0", 1.3, C, 0.8), D(52, 30, 15, GRID), S(circ(52, 30, 15), 1.8, INK)]

# Tone and colour
def _eq():
    def y(x): return 30 - 14 * math.exp(-((x - 24) ** 2) / 150) + 12 * math.exp(-((x - 52) ** 2) / 60) - 9 * math.exp(-((x - 82) ** 2) / 260)
    return grid() + [mid()] + freq(y, fill=False) + [D(24, y(24), 2.8), D(52, y(52), 2.8), D(82, y(82), 2.8)]
P["eq"] = _eq()
P["filter"] = grid() + freq(lowpass(58), fill=True) + [D(56, lowpass(58)(56), 2.6)]
P["afilt"] = grid() + freq(lowpass(40), w=1.2, a=0.5, dash=1) + freq(lowpass(62)) + [S("M8 52c4-7 8-7 12 0s8 7 12 0 8-7 12 0", 1.2, INK)]
def _filter2():
    lp = lowpass(54, 5)
    return grid() + freq(lambda x: lp(x) + 6, fill=True, step=1) + [D(54, lp(54) + 6, 2.6), S("M80 12v14M73 19h14", 1.4, INK, 0.8)]
P["filter2"] = _filter2()
P["drive"] = shaped(lambda v: math.tanh(2.6 * v) / math.tanh(2.6) * 0.9)
P["sat"] = shaped(lambda v: (math.tanh(3 * (v + .25)) - math.tanh(.75)) * 0.62)
P["crush"] = shaped(lambda v: round(v * 3) / 3, cycles=1.5)
P["dbus"] = grid() + [mid(), wave(lambda p: math.sin(p * (1 + 2.2 * math.exp(-p / 2.2))) * math.exp(-p / 9) * (0.55 + 0.45 * math.exp(-p / 1.5)), col=GHOST, w=1.2, cycles=3),
                      wave(lambda p: math.tanh(2.4 * math.sin(p * (1 + 2.2 * math.exp(-p / 2.2))) * math.exp(-p / 14)), cycles=3)]
def _stems(xs, col=C, a=1.0, top=None):
    return [S("".join(f"M{n(x)} {BASE}V{n(BASE - (top[i] if top else 1) * 40)}" for i, x in enumerate(xs)), 2.2, col, a)]
_h = [1, .8, .62, .46]
P["pshift"] = grid() + _stems([10, 22, 34, 46], GHOST, 0.9, _h) + _stems([16, 35.2, 54.4, 73.6], top=_h) + [S("M52 10h34M80 5.5l6 4.5-6 4.5", 1.3, INK)]
P["fshift"] = grid() + _stems([10, 22, 34, 46], GHOST, 0.9, _h) + _stems([50, 62, 74, 86], top=_h) + [S("M52 10h34M80 5.5l6 4.5-6 4.5", 1.3, INK)]
def _pcorr():
    r, raw, snap = Rnd(3), [], ""
    rows = [44, 44, 33, 33, 22, 33, 11, 11]
    for i in range(0, 97, 2):
        k = min(7, i // 12)
        raw.append((4 + i, rows[k] + 5.5 * math.sin(i * 0.5 + k) + (r() - .5) * 3))
    for k, y in enumerate(rows): snap += f"M{4 + k * 12} {y}h12"
    return [S("M4 11H100M4 22H100M4 33H100M4 44H100", 1, GRID), S(poly(raw), 1.2, GHOST), S(snap, 2.6)]
P["pcorr"] = _pcorr()
P["voice"] = grid() + [wave(lambda p: math.sin(p) * (0.6 + 0.4 * math.sin(p * 0.31)), col=GHOST, w=1.2, amp=9, cycles=3)] + [
    S(wave(lambda p, k=k: math.sin(p + k * 0.5) * (0.6 + 0.4 * math.sin(p * 0.31)), amp=9, cycles=3)[4].replace("M", "M", 1), 1.6, C, 1 - abs(k) * 0.3)
    for k in (-1, 1)]
def _shift(layer, dy):
    w, col, a, dash, d = layer
    out, tok, i = [], d.replace("M", " M ").replace("L", " L ").split(), 0
    res = ""
    while i < len(tok):
        if tok[i] in "ML":
            res += tok[i] + n(float(tok[i + 1])) + " " + n(float(tok[i + 2]) + dy)
            i += 3
        else: i += 1
    return (w, col, a, dash, res)
P["voice"] = grid() + [wave(lambda p: math.sin(p) * (0.6 + 0.4 * math.sin(p * 0.31)), col=GHOST, w=1.2, amp=8, cycles=3)] + [
    _shift(wave(lambda p, k=k: math.sin(p + k * 0.6) * (0.6 + 0.4 * math.sin(p * 0.31)), amp=8, cycles=3, a=1 - abs(k) * 0.25), k * 14) for k in (-1, 1)]
P["prism"] = grid() + [R(6, TOP, 3, RANGE, INK)] + [
    S(f"M{16 + k * 7} 6C{30 + k * 7} 34 {52 + k * 7} 50 {84 + k * 5} 54", 1.6, C, 1 - k * 0.3) for k in range(3)]
def _tide():
    def y(x, k): return 26 + 15 * math.sin(x / 100 * 2 * math.pi * 1.5 + k) + 4 * math.sin(x / 100 * 2 * math.pi * 6 + 2 * k)
    pts = [(2 + i, y(i, 0.6)) for i in range(101)]
    return [R(3 + i * 7, y(1 + i * 7, 0.6), 4, BASE - y(1 + i * 7, 0.6), GHOST, 0.5) for i in range(14)] + [F(poly(pts) + f"L102 {BASE}L2 {BASE}Z", C, 0.3), S(poly(pts), 1.8), D(27, 8, 2.4, INK)]
P["tide"] = _tide()
P["comb"] = grid() + freq(lambda x: 30 - 20 * math.cos((x - 3) / 98 * 2 * math.pi * 5.5) ** 5 if math.cos((x - 3) / 98 * 2 * math.pi * 5.5) > 0 else 30 - 20 * math.cos((x - 3) / 98 * 2 * math.pi * 5.5) ** 5, step=0.6)

# Modulation
P["phaser"] = grid() + freq(lambda x: 16 + sum(34 * math.exp(-((x - c) ** 2) / 14) for c in (26, 52, 78)), step=0.8) + [S("M34 8h34M62 3.5l6 4.5-6 4.5M40 3.5l-6 4.5 6 4.5", 1.3, INK)]
P["chorus"] = grid() + [wave(lambda p, k=k: math.sin(p * (1 + k * 0.07) + k * 0.5), cycles=2.2, amp=18, a=(1, .6, .6)[k], w=(1.8, 1.3, 1.3)[k]) for k in (1, 2, 0)]
def _drawn(pts, dots=True, fill=True, repeat=2):
    span, all_ = 96 / repeat, []
    for k in range(repeat): all_ += [(4 + k * span + p[0] * span, 8 + (1 - p[1]) * 46) for p in pts]
    out = grid()
    if fill: out.append(F(poly(all_) + f"L100 {BASE}L4 {BASE}Z", C, 0.28))
    out.append(S(poly(all_), 1.8))
    if dots: out += [D(x, y, 2.2, INK) for x, y in all_[:len(pts)]]
    return out
P["shaper"] = _drawn([(0, .2), (.22, 1), (.5, .45), (.72, .8), (1, .2)], fill=False)
P["ftvs"] = _drawn([(0, 1), (.04, .08), (.45, .9), (1, 1)], repeat=3)
def _ftms():
    out = grid()
    shapes = [[(0, .1), (.5, 1), (1, .1)], [(0, 1), (.25, 1), (.25, 0), (.75, 0), (.75, 1), (1, 1)], [(0, 0), (1, 1)]]
    for r, sh in enumerate(shapes):
        pts = []
        for k in range(2): pts += [(4 + (k + p[0]) * 48, 5 + r * 18 + (1 - p[1]) * 13) for p in sh]
        out.append(S(poly(pts), 1.6, C, 1 - r * 0.22))
    return out
P["ftms"] = _ftms()
def _ftsf():
    out, lit = [], {1: 1.0, 2: .55, 5: 1.0, 6: .75, 7: .5, 10: 1.0, 13: .7, 14: 1.0}
    for i in range(16):
        x, y = 4 + (i % 8) * 12.2, 8 + (i // 8) * 24
        out.append(R(x, y, 10, 20, C, lit[i]) if i in lit else R(x, y, 10, 20, GHOST, 0.45))
    return out
P["ftsf"] = _ftsf()
def _vocoder():
    def env(x): return 10 + 30 * math.exp(-((x - 30) ** 2) / 160) + 22 * math.exp(-((x - 68) ** 2) / 220)
    out = []
    for i in range(16):
        x = 5 + i * 6
        out.append(R(x, BASE - env(x + 2), 4, env(x + 2)))
    return out + freq(lambda x: BASE - env(x) - 3, col=INK, w=1.2, a=0.8)
P["vocoder"] = _vocoder()
def _crk():
    out, lev = [], [1, .3, .6, .3, 1, .3, .6, .3, .8, .25, .5, .25, .8, .25, .5, .25]
    for i, l in enumerate(lev):
        out.append(R(4 + i * 6, 4, 4.4, 52, GHOST, 0.4))
        out.append(R(4 + i * 6, 56 - l * 52, 4.4, l * 52))
    return out
P["crk"] = _crk()

# Stereo and utility
P["ftrot"] = grid() + [mid(), wave(math.sin, col=GHOST, w=1.2), wave(lambda p: math.sin(p - 1.3)), S("M17 6h12M24 2.5l5 3.5-5 3.5", 1.3, INK)]
P["util"] = grid() + [F("M6 56L98 56L98 10Z", C, 0.28), S("M6 56L98 10", 1.8), S("M62 6V56", 1, INK, 0.7, 1), D(62, 28, 3, INK)]
def _imager():
    out = [S("M52 4V56", 1, GHOST)]
    for i, w in enumerate((8, 34, 62, 90)): out.append(R(52 - w / 2, 45 - i * 12.5, w, 8.5, C, 0.55 + i * 0.15))
    return out
P["imager"] = _imager()
P["ftrack"] = [S("M4 30h12M88 30h12M16 30V12h72v18M16 30v18h72V30M16 30h72", 1.6), R(40, 7, 24, 10), R(34, 25, 36, 10), R(44, 43, 16, 10), D(4, 30, 2.6, INK), D(100, 30, 2.6, INK)]
P["sdly"] = grid() + [R(20, 10, 5, 46, GHOST, 0.8), R(27, 30, 5, 26, GHOST, 0.8), R(48, 10, 5, 46), R(55, 30, 5, 26), S("M22 5h28M44 1.5l6 3.5-6 3.5", 1.3, INK)]

# Analysis
def _spec():
    out, r = [], Rnd(41)
    pk = []
    for i in range(24):
        x = 4 + i * 4
        h = (16 + 30 * math.exp(-((i - 6) ** 2) / 40) + 12 * math.exp(-((i - 17) ** 2) / 18)) * (0.75 + 0.25 * r())
        out.append(R(x, BASE - h, 3, h)); pk.append((x + 1.5, BASE - h * 1.12 - 2))
    return out + [S(poly(pk), 1.2, INK, 0.8)]
P["spec"] = _spec()
P["loud"] = [R(6, 9, 90, 9, GHOST, 0.45), R(6, 26, 90, 9, GHOST, 0.45), R(6, 43, 90, 9, GHOST, 0.45), R(6, 9, 74, 9), R(6, 26, 58, 9), R(6, 43, 64, 9), S("M72 4V56", 1.4, INK, 0.9, 1)]
P["tuner"] = [S("M12 50A40 40 0 0 1 92 50", 1.6, GHOST), S("M52 10v7M24 22l5 5M80 22l-5 5", 1.4, GHOST), S("M52 50L60 14", 2.2), D(52, 50, 4), S("M52 4v4", 1.6, INK)]
def _measure():
    out = [S("M52 4V56M4 30H100", 1, GRID)]
    for i in range(6): out.append(R(8 + i * 6.6, 26 - (8, 14, 18, 12, 9, 5)[i], 4.4, (8, 14, 18, 12, 9, 5)[i]))
    out += [S("M60 16c4-10 8-10 12 0s8 10 12 0 8-10 12 0", 1.6), R(8, 37, 38, 5, GHOST, 0.5), R(8, 37, 27, 5), R(8, 46, 38, 5, GHOST, 0.5), R(8, 46, 31, 5),
            S(circ(77, 43, 9), 1.2, GHOST), S("M71 49L83 37", 1.6)]
    return out
P["measure"] = _measure()

# Note effects: grey notes go in, coloured notes come out
P["chord"] = notes([(6, 2, 34), (56, 3, 34)], [(6, 5, 34), (6, 7, 34), (56, 5, 34), (56, 8, 34)] + [(6, 2, 34), (56, 3, 34)])
def _bnotes():
    out, arcs, x, gap, k = [], "", 6.0, 30.0, 0
    ns = [(2, 4, 8)]
    while k < 6:
        x2 = x + gap
        arcs += f"M{n(4 + x + 2)} {n(52 - 4 * 5.4)}Q{n(4 + (x + x2) / 2 + 2)} {n(52 - 4 * 5.4 - gap * 1.25)} {n(4 + x2 + 2)} {n(52 - 4 * 5.4)}"
        ns.append((x2 - 2, 4, max(2.5, 8 - k * 1.1)))
        x, gap, k = x2, gap * 0.68, k + 1
    return notes([], ns[1:], [note(*ns[0], col=INK), S(arcs, 1, INK, 0.55, 2)])
P["bnotes"] = _bnotes()
P["arp"] = notes([(2, 1, 92), (2, 4, 92), (2, 7, 92)], [(2 + i * 11.7, (1, 4, 7, 4)[i % 4], 9) for i in range(8)])
P["mutil"] = notes([(4, 2, 14), (26, 5, 14), (48, 4, 14), (70, 7, 14)], [(4, 3, 14), (26, 6, 14), (48, 3, 14), (70, 8, 14)], [S("M4 33.8H100M4 17.6H100M4 6.8H100", 1, C, 0.45, 1)])
P["nrep"] = notes([(4, 4, 88)], [(4 + i * 11.5, 6, 7.5) for i in range(8)])
P["nstrum"] = notes([(4, 1, 30), (4, 3, 30), (4, 5, 30), (4, 7, 30)], [(48 + i * 7, 1 + i * 2, 40 - i * 7) for i in range(4)])
P["nlatch"] = notes([(4, 3, 10), (52, 6, 10)], [(4, 3, 48), (52, 6, 42)], [note(4, 3, 10, INK), note(52, 6, 10, INK)])
P["nlen"] = notes([(4, 7, 30), (28, 6, 6), (52, 7, 42), (76, 6, 12)], [(4, 3, 18), (28, 2, 18), (52, 3, 18), (76, 2, 18)])
P["nquant"] = [S("".join(f"M{n(4 + i * 16)} 4V56" for i in range(7)), 1, GRID)] + [note(s, r, 10, GHOST, 0.8) for s, r in ((4, 7, ), (20, 7), (44, 6), (70, 7))] + [
    note(s, r, 10) for s, r in ((0, 3), (16, 3), (48, 2), (64, 3))]
P["nvel"] = level([(0, 0), (.25, .5), (.5, .76), (.75, .92), (1, 1)], [[(0, 0), (.25, .5), (.5, .76), (.75, .92), (1, 1)]])
P["nfilt"] = notes([(4, 9, 16), (30, 0, 16), (62, 8.6, 16)], [(16, 4, 16), (44, 5.5, 16), (76, 3, 16)], [hline(52 - 7.2 * 5.4 + 4), hline(52 - 1.6 * 5.4)])
P["nmono"] = notes([(4, 1, 26), (4, 4, 26), (36, 2, 26), (36, 5, 26), (68, 1, 26), (68, 3, 26)], [(4, 7, 26), (36, 8, 26), (68, 6, 26)])
P["nrand"] = notes([(4 + i * 16, 4, 11) for i in range(6)], [(4 + i * 16, (6, 2, 7, 4, 1, 8)[i], 11) for i in range(6)])
def _nacc():
    out = []
    for i in range(12):
        l = (1, .45, .6, .45)[i % 4]
        out += [R(5 + i * 8, yof(.6), 5, .6 * RANGE, GHOST, 0.6), R(5 + i * 8, yof(l), 5, l * RANGE)]
    return out
P["nacc"] = _nacc()
P["ndelay"] = notes([(4, 6, 18), (36, 7, 18)], [(28, 2, 18), (60, 3, 18)], [S("M14 28h22M30 24l6 4-6 4", 1.3, INK)])
P["nharm"] = notes([(4, 2, 18), (28, 4.6, 18), (52, 6.4, 18), (76, 3.3, 18)], [(4, 1.7, 18), (28, 4.7, 18), (52, 7.7, 18), (76, 4.7, 18), (52, 4.7, 18)], [S("M4 44.8H100M4 28.6H100M4 12.4H100", 1, C, 0.45, 1)])
P["ntide"] = notes([], [(4 + i * 12, (2, 4, 5, 7, 8, 6, 4, 3)[i], 9) for i in range(8)], [S(poly([(2 + i, 50 + 5 * math.sin(i / 100 * 2 * math.pi * 2.5)) for i in range(101)]), 1.6, INK)])
P["nseq"] = notes([(2, 0, 94)], [(2 + i * 12, (3, 5, 3, 8, 6, 3, 5, 7)[i], 9) for i in range(8) if i != 2])
P["nbend"] = [S("M4 14.5H100M4 30.7H100M4 46.9H100", 1, GRID), S("M6 46C22 46 20 18 40 18H98", 4), S("M6 18h30", 1, GHOST, 1, 1)]
# one melody, and the voices it becomes: slower and lower, higher and later
P["ncan"] = notes([(4, 6, 9), (14, 8, 9), (24, 5, 9), (34, 7, 9)], [(4, 1, 20), (25, 2.4, 20), (46, .4, 20), (67, 1.6, 20), (52, 6, 9), (62, 8, 9), (72, 5, 9), (82, 7, 9)])
def _cells(rows, x0=6, y0=6, d=8, new=()):   # a drawing of cells; those in `new` are white
    return [R(x0 + x * d, y0 + y * d, d - 1.6, d - 1.6, INK if (x, y) in new else C, 1 if ch == "#" else .14) for y, r in enumerate(rows) for x, ch in enumerate(r)]
P["colny"] = _cells(["...#........", "....#...##..", "..###...##..", "......#.....", ".....##.....", "......##...."], 5, 6, 8, {(3, 0), (6, 3)})
def _ring(cx, cy, rx, ry, k): return [(cx + rx * q * math.cos(i * math.tau / len(k) - math.pi / 2), cy + ry * q * math.sin(i * math.tau / len(k) - math.pi / 2)) for i, q in enumerate(k)]
def _nhab():
    p = _ring(52, 30, 40, 24, (.9, .6, 1, .72, .5, .85, .6, .95))
    return [S(poly(p) + "Z", 1.4, C, .5), S(poly(p[:4]), 4.5, C, .75)] + [F(circ(x, y, 3.6), INK if i == 1 else C) for i, (x, y) in enumerate(p)]
P["nhab"] = _nhab()
P["nmet"] = [S("M10 16L38 10L68 12L94 24", 4, C), S("M10 16L26 48L54 33L68 12", 4, GHOST, .9), S("M26 48L60 52L86 46L94 24", 4, C, .5)] + [F(circ(x, y, 4), INK) for x, y in ((10, 16), (38, 10), (68, 12), (94, 24), (26, 48), (54, 33), (60, 52), (86, 46))]
P["nffl"] = [F(circ(x, y, r * 2.4), C, .2) for x, y, r in ((22, 20, 4), (50, 36, 4), (80, 16, 4))] + [F(circ(x, y, r), INK if r > 3 else C, 1 if r > 3 else .6) for x, y, r in ((22, 20, 3.4), (50, 36, 3.4), (80, 16, 3.4), (36, 12, 2), (64, 22, 2), (14, 42, 2), (90, 42, 2), (70, 48, 2), (34, 50, 2))]
P["nans"] = [R(4, 8, 45, 38, GHOST, .22), R(55, 8, 45, 38, C, .2)] + [note(*q, col=GHOST) for q in ((8, 6, 8), (17, 7.6, 8), (26, 5, 8), (36, 3.4, 9))] + [note(*q) for q in ((59, 3.4, 8), (68, 1.8, 8), (77, 4.4, 8), (87, 6, 9))]
def _nlfo():
    pts = [(6 + i, 30 - 16 * min(1, max(0, (i - 26) / 40)) * math.sin((i - 26) * 0.42)) for i in range(0, 93)]
    return [S("M4 14.5H100M4 30.7H100M4 46.9H100", 1, GRID), S(poly(pts), 3)]
P["nlfo"] = _nlfo()
def _sing():
    rows = [3, 3, 5, 5, 6, 4, 4, 2]
    raw = [(4 + i, 52 - (rows[min(7, i // 12)] + 0.6 * math.sin(i * 0.45)) * 5.4 + 2) for i in range(0, 96, 2)]
    return notes([], [(k * 12, r, 11) for k, r in enumerate(rows)], [S(poly(raw), 1.3, INK, 0.85)])
P["sing"] = _sing()
def _snps():
    cols = [(14, (14, 30, 46)), (40, (10, 23.3, 36.6, 50)), (66, (14, 30, 46)), (90, (22, 38))]
    out, d = [], ""
    for a, b in zip(cols, cols[1:]):
        for ya in a[1]:
            for yb in b[1]: d += f"M{a[0]} {ya}L{b[0]} {yb}"
    out.append(S(d, 0.8, C, 0.4))
    for i, (x, ys) in enumerate(cols):
        out += [D(x, y, 3.2, GHOST if i == 0 else C) for y in ys]
    return out
P["snps"] = _snps()

# creative devices, group Time
def _abac():
    out, late = grid(), [0, 0, 1, 2, 0, 3, 1, 2]
    for k, s in enumerate(late):
        x, y = 8 + k * 12.6, 50 - s * 12
        out += [S(f"M{n(x)} 4V56", 1.2, GHOST), F(f"M{n(x - 5)} {n(y)}l2.5 -4h5l2.5 4l-2.5 4h-5Z", C if s else INK, 1 if s else 0.8)]
    return out
P["abac"] = _abac()
def _colib():
    out = [S("M3 55H101", 1.2, GHOST)]
    for i, h in enumerate((20, 9, 14, 26, 8, 17, 11, 22)):
        x = 9 + i * 12.4
        out += [S(f"M{n(x)} 55V{n(55 - h)}", 1.2, GHOST), D(x, 55 - h, 3, GHOST)]
    def bird(x, y, a):   # beak down to the right
        return [F(f"M{n(x - 9)} {n(y - 1)}q6 -6 13 0l8 5l-9 -2q-6 4 -12 -3l-8 4z", C, a), F(f"M{n(x - 2)} {n(y - 3)}l-7 -10l11 8z", INK, .8 * a)]
    return out + bird(36, 17, 1) + bird(84, 22, .6)
P["colib"] = _colib()
def _bsig():   # a television, its card in blocks, a strip gone
    out = [S("M22 6h60a5 5 0 0 1 5 5v36a5 5 0 0 1-5 5h-60a5 5 0 0 1-5-5v-36a5 5 0 0 1 5-5z", 1.6, INK, .8)]
    for i in range(7):
        x = 22 + i * 8.6
        out.append(F(f"M{n(x)} 11h8v{n(22 if i % 3 else 12)}h-8z", C if i % 2 else INK, .85 if i % 2 else .35))
        if i % 3 != 1: out.append(F(f"M{n(x)} 39h8v8h-8z", C if i % 2 else INK, .55 if i % 2 else .25))
    return out
P["bsig"] = _bsig()
def _pcard():   # a card with a cut corner, its holes
    out = [F("M16 5H100V59H6V15Z", C, .9)]
    holes = {(1, 0), (3, 2), (4, 2), (5, 1), (7, 3), (8, 3), (9, 0), (11, 4), (12, 1), (12, 4), (13, 4)}
    for k in range(14):
        for r in range(5):
            x, y = 12 + k * 6.1, 12 + r * 9
            out.append(R(x, y, 3.4, 6.2, INK, 1) if (k, r) in holes else R(x + .9, y + 2, 1.6, 2.2, INK, .3))
    return out
P["pcard"] = _pcard()
# ---- G3 spectrum (25 Dec 2026)
def _tala():
    """the sound going in as a grey outline, laid again out of tiles"""
    lv = [3, 5, 4, 2, 4, 6, 5, 3, 2, 4, 3]
    top = [(6 + i * 9.2, BASE - v * 8.2 - 1.5) for i, v in enumerate(lv)]
    curve = f"M2 {n(BASE - 14)}" + "".join(f"Q{n(x)} {n(y)} {n(x + 4.6)} {n((y + top[min(i + 1, len(top) - 1)][1]) / 2)}" for i, (x, y) in enumerate(top))
    out, r = [], Rnd(5)
    for i, v in enumerate(lv):
        for k in range(v):
            x, y = 2 + i * 9.2, BASE - (k + 1) * 8.2
            out.append(R(x, y, 7.8, 7.4, C, .35 + .11 * k))
            q = int(r() * 3)
            if q == 0: out.append(F(f"M{n(x)} {n(y)}h5a5 5 0 0 1 -5 5z", INK, .75))
            elif q == 1: out.append(F(poly([(x + 3.9, y + .8), (x + 6.8, y + 3.7), (x + 3.9, y + 6.6), (x + 1, y + 3.7)]) + "Z", INK, .75))
            else: out.append(F(f"M{n(x + 7.8)} {n(y + 7.4)}h-5a5 5 0 0 1 5 -5z", INK, .75))
    return out + [S(curve, 1.6, GHOST)]
P["tala"] = _tala()
def _chim():
    """two animals and the one between them that has something of both"""
    def blob(x, y, r, v):
        pts = []
        for i in range(24):
            a = math.pi * (i + .5) / 12; q = r * (.62 + .5 * v[i if i < 12 else 23 - i])
            pts.append((x + q * math.sin(a), y + q * math.cos(a)))
        return poly(pts) + "Z"
    a = [.6, .5, .7, .5, .4, .3, .3, .3, .4, .9, .5, .2]; b = [.3, .5, .3, .7, .3, .7, .3, .7, .3, .4, .7, .6]
    m = [(x + y) / 2 for x, y in zip(a, b)]; out = []
    for x, y, r, v, c, w in ((17, 34, 13, a, INK, .55), (91, 34, 13, b, INK, .55), (54, 31, 23, m, C, 1)):
        p = blob(x, y, r, v); out += [F(p, c, .28 * w), S(p, 1.9, c, w)]
        for s in (-1, 1): out.append(F(circ(x + s * r * .28, y - r * .05, r * .12), c, w))
    return out
P["chim"] = _chim()
def _dune():
    """ridges of sand one behind the other under a low sun, grains flying off the crest"""
    out = [F(circ(78, 13, 7), INK, .85)]
    for k, (y, h, a) in enumerate(((30, 11, .3), (40, 14, .5), (52, 17, .85))):
        top = [(x, y - h * max(0, math.sin((x + k * 23) / 13.5)) ** 1.6 - 2 * math.sin(x / 8 + k)) for x in range(2, 103, 4)]
        out += [F(poly([(2, 60)] + top + [(102, 60)]) + "Z", C, a * .45), S(poly(top), 1.6, C, a)]
    return out + [S("M20 20h9M33 15h6M44 22h11M60 27h5", 1.4, GHOST)]
P["dune"] = _dune()
# ---- end G3
# group Ringing and feedback
def _ceiba():
    out, d = [S("M30 56H74", 1, GHOST)], {}
    def grow(x, y, a, ln, lv):
        x2, y2 = x + math.sin(a) * ln * 1.25, y - math.cos(a) * ln
        d.setdefault(lv, []).append(f"M{n(x)} {n(y)}L{n(x2)} {n(y2)}")
        if lv < 4:
            for s in (-1, 1): grow(x2, y2, a * .8 + s * (.62 - .06 * lv), ln * .72, lv + 1)
    grow(52, 56, 0, 17, 0)
    for lv, v in d.items(): out.append(S("".join(v), 3.4 * .68 ** lv, C, 1 if lv != 2 else .7))
    out += [D(22, 9, 1.8, INK), D(52, 5, 1.8, INK), D(80, 12, 1.8, INK)]
    return out
P["ceiba"] = _ceiba()
P["obsid"] = [F("M8 20L34 5L84 8L97 26L92 50L58 60L14 54Z", GHOST, .5), S("M8 20L34 5L84 8L97 26L92 50L58 60L14 54Z", 1, GHOST),
              F("M50 32L38 18L66 15Z", C, .3), F("M50 32L70 44L52 50Z", C, .3),
              S("M50 32L43 27L38 18L31 13M50 32L57 25L66 15L73 13M50 32L62 35L70 44L82 46M50 32L49 42L52 50L48 56M50 32L38 36L28 34L17 40", 2.4, C),
              S("M38 18L66 15M70 44L52 50L28 34", 1, C, .7), D(50, 32, 3.2, INK)]

def _serp():   # a snake that bites its tail: thinner and paler towards the tail, the head on top looks right
    out, N = [], 26
    at = lambda u, r=22: (52 + r * math.sin(-.2 - u * (2 * math.pi - .55)), 34 - r * math.cos(-.2 - u * (2 * math.pi - .55)))
    for i in range(N):
        (x, y), (x2, y2) = at(i / N), at((i + 1.15) / N)
        out.append(S(f"M{n(x)} {n(y)}L{n(x2)} {n(y2)}", 7.5 - 5.5 * i / N, C, round(1 - .6 * i / N, 2)))
    return out + [F("M44 11C45 6 53 5 62 8L51 12Z"), F("M44 12C45 19 52 19 60 17L51 12Z"), D(50, 9.5, 1.2, INK)]
P["serp"] = _serp()
# creative devices, group G5
def _thrt():
    lip = "M14 30C26 11 42 8 52 15C62 8 78 11 90 30C78 48 64 53 52 53C40 53 26 48 14 30ZM24 30C36 39 44 42 52 42C60 42 68 39 80 30C68 22 60 21 52 25C44 21 36 22 24 30Z"
    return grid() + [F(lip, C, 1), F("M34 35.500C40 30.500 46 30 52 32C58 30 64 30.500 70 35.500C64 40 58 42 52 42C46 42 40 40 34 35.500Z", INK, .8)]
P["thrt"] = _thrt()

# ------------------------------------------------------------------------------------------------ the logos (24 x 24)
def lr(x, y, w, h, col=0, a=1.0): return (0, col, a, 0, rect(x, y, w, h))
def lf(d, col=0, a=1.0): return (0, col, a, 0, d)
def ls(d, w=2.4, col=0, a=1.0): return (w, col, a, 0, d)
def ld(x, y, r, col=0, a=1.0): return (0, col, a, 0, circ(x, y, r))

L = {
    "comp": [lf("M5 3h14l-7 8z"), lr(4, 14, 16, 6)],
    "glue": [lr(5, 3, 3, 18), lr(10.5, 3, 3, 18), lr(16, 3, 3, 18), lr(2.5, 9.5, 19, 5, 1)],
    "limit": [lr(2.5, 4, 19, 3, 1), lf("M3 21L8 9h2.5l1.5 5 1.5-5H16l5 12z")],
    "gate": [lr(4, 15, 3.5, 5, 0, .4), lr(10.2, 4, 3.6, 16), lr(16.5, 14, 3.5, 6, 0, .4), lr(2.5, 11, 19, 1.6, 1)],
    "ott": [lf("M7 2h10l-5 6z"), lf("M7 22h10l-5-6z"), lr(4, 10, 4, 4), lr(10, 10, 4, 4), lr(16, 10, 4, 4)],
    "deess": [ls("M17 6.5c-3-3.4-10-2.6-10 1.6s10 3 10 8-7.6 5.4-10.6 1.8", 2.8), ls("M4 20.5L20 3.5", 2, 1)],
    "side": [ls("M3 18V6l8 12V6l8 12", 2.6)],
    "duck": [ls("M3 7h4c2.4 0 2.6 10 5 10s2.6-10 5-10h4", 2.6)],
    "clip": [lr(3, 3.5, 18, 2.6, 1), ls("M3 19l4-9h10l4 9", 2.6)],
    "mband": [lr(4, 10, 4, 10), lr(10, 4, 4, 16), lr(16, 13, 4, 7)],
    "trans": [lf("M3 20L8 3l3.4 11H21v6z")],
    "reson": [ls("M3 19l3-8 3 8 3-12 3 12 3-7 3 7", 2), lr(2.5, 4, 19, 2.4, 1)],
    "delay": [ld(5, 12, 2.6), ls("M9.5 7.5a6.4 6.4 0 0 1 0 9", 2.6), ls("M14 4.6a10.5 10.5 0 0 1 0 14.8", 2, 0, .75), ls("M18.5 2a14.4 14.4 0 0 1 0 20", 1.4, 0, .5)],
    "tdelay": [ls(circ(7, 9.5, 4)), ls(circ(17, 9.5, 4)), ls("M3.5 19.5h17", 2.6)],
    "bdelay": [ld(5.5, 5.5, 3.2), ls("M4 21q3.5-14 7 0q2.5-9 5 0q1.6-5.5 3.2 0", 2.2)],
    "etape": [ls(circ(12, 12, 8.4)), ld(12, 12, 2.2), ld(12, 6.6, 1.4, 1), ld(7.3, 14.7, 1.4, 1), ld(16.7, 14.7, 1.4, 1)],
    "reverb": [ls(rect(3.2, 3.2, 17.6, 17.6)), lr(8.6, 8.6, 6.8, 6.8)],
    "hall": [ls("M4 21V11.5a8 8 0 0 1 16 0V21", 2.6), ls("M9.5 21v-8.5a2.5 2.5 0 0 1 5 0V21", 2.2)],
    "conv": [ls("M4 3v18M8.2 7v10M12.2 5.5v13M16.2 9.5v5M20 11v2")],
    "kstone": [lf("M7.5 4h9l4.5 16H3z"), lr(10.3, 9, 3.4, 11, 1)],
    "blur": [ls("M4 6.5h16", 3), ls("M7 12h13", 3, 0, .7), ls("M10 17.5h10", 3, 0, .45)],
    "clouds": [ld(7, 8, 3.4), ld(15.5, 6.5, 2.2), ld(17, 14, 3.8), ld(8.5, 16.5, 2.4), ld(12, 11.5, 1.4, 1)],
    "tstop": [ls("M3 12c1.2-5 2.4-5 3.6 0s2.6 5 4 0", 2.2), lr(13.5, 6.5, 7.5, 11)],
    "vdelay": [ld(5.5, 18.5, 2.8), ls("M9 15L19 5M12 5h7v7", 2.4)],
    "bhole": [ld(12, 12, 5.6), ls("M2.5 12a9.5 3.4 0 1 0 19 0a9.5 3.4 0 1 0 -19 0", 1.8, 1)],
    "eq": [ls("M3 14c2.5-9 5.5-9 8.5 0s6.5 5 9.5-4", 2.6), ld(7.2, 7.4, 2.4, 1)],
    "filter": [lf("M3 20.5V7.5h7.5c5.5 0 7 6 10.5 13z")],
    "afilt": [ls("M3 20.5V12h5.5c5 0 6.5 4 9.5 8.5", 2.6), ls("M7 5h11M15.2 2.6L18.4 5l-3.2 2.4M9.8 2.6L6.6 5l3.2 2.4", 1.6, 1)],
    "filter2": [ls("M3 14h5l3.5-9L15 14c1.2 3.4 3 5.4 6 6", 2.6)],
    "drive": [ls("M4 20C13 20 11 4 20 4", 3), ls("M4 4h5M15 20h5", 1.8, 1)],
    "sat": [ls("M3 9c3-7 6-7 9 0s6 7 9 0", 2.6), ls("M3 16c3-7 6-7 9 0s6 7 9 0", 2.6, 0, .55)],
    "crush": [ls("M3 20h4.5v-4.5H12V11h4.5V6.5H21", 2.6)],
    "dbus": [ls("M4 8a8 3.4 0 1 0 16 0a8 3.4 0 1 0 -16 0", 2.2), ls("M4 8v8c0 4.6 16 4.6 16 0V8", 2.2)],
    "pshift": [ls("M5.5 20v-8M11 20V8", 2.6, 0, .6), ls("M17 20V5M13.2 8.6L17 4.4l3.8 4.2", 2.6)],
    "fshift": [ls("M6 20V5", 2.6), ls("M10 12.5h10M16.4 9l3.6 3.5-3.6 3.5", 2.2, 1)],
    "pcorr": [ls("M8 3v7a4 4 0 0 0 8 0V3M12 14v7", 2.6)],
    "voice": [ls("M3 12c3-6.5 15-6.5 18 0c-3 6.5-15 6.5-18 0Z", 2.4), ls("M7.5 12h9", 2.2, 1)],
    "prism": [ls("M12 4l9 16H3z", 2.4), ls("M14.5 12l7.5-3M15 14.5l7 1", 1.5, 1)],
    "tide": [ls("M2.5 8c3.2-4.6 6.4-4.6 9.5 0s6.3 4.6 9.5 0", 2.6), ls("M6 13v7M12 15v5M18 13v7", 2.4, 1)],
    "comb": [lr(3, 3.5, 18, 4.5), ls("M5 8v12.5M9.7 8v12.5M14.3 8v12.5M19 8v12.5", 2.2)],
    "phaser": [ls(circ(12, 12, 8.4), 2.2), ls("M4 12c3-5.4 5-5.4 8 0s5 5.4 8 0", 2.2, 1)],
    "chorus": [ls("M3 6.5c3-3 6 3 9 0s6 3 9 0", 2.4), ls("M3 12c3-3 6 3 9 0s6 3 9 0", 2.4, 0, .7), ls("M3 17.5c3-3 6 3 9 0s6 3 9 0", 2.4, 0, .45)],
    "shaper": [ls("M3 18L9 6l5.5 9L21 6", 2.4), ld(9, 6, 2.2, 1), ld(14.5, 15, 2.2, 1)],
    "ftvs": [lf("M3 20V5c1.6 8.5 4 13 8 15zM13 20V5c1.6 8.5 4 13 8 15z")],
    "ftms": [lr(3.5, 3.5, 7.5, 7.5), lr(13, 3.5, 7.5, 7.5, 0, .55), lr(3.5, 13, 7.5, 7.5, 0, .55), lr(13, 13, 7.5, 7.5, 1)],
    "ftsf": [lr(3, 13, 3.6, 7), lr(8.1, 4, 3.6, 16), lr(13.2, 9, 3.6, 11, 0, .55), lr(18.3, 13, 3.6, 7)],
    "vocoder": [ls("M4 10v4M8 7v10M12 3.5v17M16 7v10M20 10v4", 2.6)],
    "crk": [lf("M12 3l4.5 8h-9zM7.5 12l4.5 8H3zM16.5 12l4.5 8h-9z")],
    "ftrot": [ls("M19.5 12a7.5 7.5 0 1 1-2.6-5.7", 2.4), lf("M14.5 2.5l5.8 0.6-2 5.6z")],
    "util": [ls("M6 3v18M12 3v18M18 3v18", 1.8, 0, .7), lr(3.6, 6, 4.8, 3.6, 1), lr(9.6, 14, 4.8, 3.6, 1), lr(15.6, 9, 4.8, 3.6, 1)],
    "imager": [lf("M10 12L3 5v14zM14 12l7-7v14z")],
    "ftrack": [ls("M3 12h3.5M17.5 12H21M6.5 5v14M17.5 5v14M6.5 5h11M6.5 12h11M6.5 19h11", 2)],
    "sdly": [lr(4, 5, 3.4, 14, 0, .5), lr(14, 5, 3.4, 14), ls("M8.6 12h4.2", 1.8, 1)],
    "spec": [lr(3, 14, 3, 6), lr(7.5, 8, 3, 12), lr(12, 3.5, 3, 16.5), lr(16.5, 10, 3, 10), lr(21, 15, 1.5, 5)],
    "loud": [lr(3, 4.5, 18, 4), lr(3, 10, 11, 4, 0, .7), lr(3, 15.5, 14.5, 4)],
    "tuner": [ls("M3.5 17.5a8.5 8.5 0 0 1 17 0", 2.4), ls("M12 17.5L15 7", 2.2, 1), ld(12, 17.5, 2.4)],
    "measure": [ls(rect(3, 7.5, 18, 9), 2), ls("M7 7.5v4M11 7.5v3M15 7.5v4M19 7.5v3", 1.6)],
    "chord": [ld(9.3, 18, 2.8), ld(9.3, 12, 2.8), ld(9.3, 6, 2.8), ls("M13.5 18V3.5", 2.2)],
    "bnotes": [ld(12, 6, 3.4), lr(3, 14, 5, 7), lr(9.5, 14, 5, 7, 1), lr(16, 14, 5, 7)],
    "arp": [ld(5, 18.5, 2.3), ld(10, 14, 2.3), ld(15, 9.5, 2.3), ld(20, 5, 2.3)],
    "mutil": [lr(3.5, 3.5, 7.5, 7.5), lr(13, 13, 7.5, 7.5), ld(16.8, 7.2, 3.9, 1), ld(7.2, 16.8, 3.9, 1)],
    "nrep": [lr(3, 9.5, 3.4, 5), lr(8.2, 9.5, 3.4, 5), lr(13.4, 9.5, 3.4, 5), lr(18.6, 9.5, 3.4, 5)],
    "nstrum": [lr(3, 16, 10, 3.2), lr(6, 10.4, 10, 3.2), lr(9, 4.8, 10, 3.2), ls("M18 19L21 5", 1.8, 1)],
    "nlatch": [ls("M7.5 11V8a4.5 4.5 0 0 1 9 0v3", 2.4), lr(5, 11, 14, 10)],
    "nlen": [ls("M4 6v12M20 6v12", 2.6), ls("M4 12h16", 2.6, 1)],
    "nquant": [ls("M8 3v18M16 3v18M3 8h18M3 16h18", 1.6, 0, .7), ld(16, 8, 3.2, 1)],
    "nvel": [lr(3.5, 14, 3.2, 6.5), lr(8.5, 10.5, 3.2, 10), lr(13.5, 7, 3.2, 13.5), lr(18.5, 3.5, 3.2, 17)],
    "nfilt": [lf("M3 4h18l-7 8v8.5l-4-2V12z")],
    "nmono": [ls(circ(12, 12, 8.4), 2.2), ld(12, 12, 3.6)],
    "nrand": [ls(rect(3.5, 3.5, 17, 17), 2.2), ld(8, 8, 1.7), ld(12, 12, 1.7), ld(16, 16, 1.7)],
    "nacc": [ls("M5 6l14 6-14 6", 3)],
    "ndelay": [ls(circ(12, 12, 8.4), 2.2), ls("M12 7v5.2l3.8 2", 2.2, 1)],
    "nharm": [ld(6.8, 17.5, 2.9), ld(16.8, 15.5, 2.9), ls("M9.7 17.5V5.5l10-2v12", 2)],
    "ntide": [ls("M2.5 17c3.2-4.6 6.4-4.6 9.5 0s6.3 4.6 9.5 0", 2.6), ld(6, 9, 2.3, 1), ld(12, 6, 2.3, 1), ld(18, 9.5, 2.3, 1)],
    "nseq": [ld(5.5, 5.5, 2.1), ld(12, 5.5, 2.1, 0, .45), ld(18.5, 5.5, 2.1, 0, .45), ld(5.5, 12, 2.1, 0, .45), ld(12, 12, 2.1), ld(18.5, 12, 2.1, 0, .45), ld(5.5, 18.5, 2.1, 0, .45), ld(12, 18.5, 2.1, 0, .45), ld(18.5, 18.5, 2.1)],
    "nbend": [ls("M4 19.5c9 0 14-4.5 14-13", 2.6), ls("M13.8 9.5L18 5l4.2 4.5", 2.2)],
    "ncan": [ls("M4 7h9M4 12h15M4 17h6", 2.4), lf("M15 4.2l5 2.8-5 2.8z", 1), lf("M12.5 14.2l5 2.8-5 2.8z", 1)],
    "colny": [lf(rect(9.4, 3, 5.2, 5.2)), lf(rect(15.8, 9.4, 5.2, 5.2)), lf(rect(3, 15.8, 5.2, 5.2)), lf(rect(9.4, 15.8, 5.2, 5.2), 1), lf(rect(15.8, 15.8, 5.2, 5.2))],
    "nhab": [ls(circ(12, 12, 8.2), 2), ld(12, 3.8, 3, 1), ld(19.1, 16.1, 2.4), ld(4.9, 16.1, 2.4)],
    "nmet": [ls("M4 7h7l5 10h4", 2.6), ls("M4 17h7l5-10h4", 2.6, 1), ld(13.5, 12, 3)],
    "nffl": [ld(12, 12, 3.2, 1), ls("M12 3v2.6M12 18.4V21M3 12h2.6M18.4 12H21M5.6 5.6l1.9 1.9M16.5 16.5l1.9 1.9M18.4 5.6l-1.9 1.9M7.5 16.5l-1.9 1.9", 2)],
    "nans": [lf("M3 4h11v8H8l-3 3v-3H3z"), lf("M10 13.5h6V9h5v8.5h-2v3l-3-3h-6z", 1)],
    "nlfo": [ls("M3 12c1.8-7.5 4.4-7.5 6.2 0s4.4 7.5 6.2 0", 2.6), ld(19.5, 12, 2.2, 1)],
    "sing": [lf("M9 6a3 3 0 0 1 6 0v5a3 3 0 0 1 -6 0z"), ls("M6 11a6 6 0 0 0 12 0M12 17v4", 2.2)],
    "snps": [ls("M5 6l7 6-7 6M19 6l-7 6 7 6", 1.4, 0, .6), ld(5, 6, 2.6), ld(5, 18, 2.6), ld(12, 12, 2.9, 1), ld(19, 6, 2.6), ld(19, 18, 2.6)],
    # creative devices, group Time
    "abac": [ls("M6 3v18M12 3v18M18 3v18", 1.6, 0, .6), ld(6, 17, 2.9), ld(12, 11.5, 2.9), ld(18, 6, 2.9, 1)],
    "pcard": [ls("M8 5h12v14H4V9z", 1.6), lf("M8 9h1.8v3.4H8zM11.5 13h1.8v3.4h-1.8zM15 9h1.8v3.4H15z", 1)],
    "bsig": [ls("M4 5h16v12h-16z", 1.6), lf("M6 7h3v5h-3zM11 7h3v3h-3zM15 11h3v4h-3z", 1), ls("M8 20h8", 1.6, 0, .6)],
    "colib": [lf("M3 13q5-5 11-1l8 5-9-2q-5 4-9-1l-3 4z"), lf("M10 11L5 3l9 7z", 1)],
    # G3 spectrum
    "tala": [lf("M3 3h8.2a8.2 8.2 0 0 1 -8.2 8.2zM21 3v8.2a8.2 8.2 0 0 1 -8.2 -8.2zM3 21v-8.2a8.2 8.2 0 0 1 8.2 8.2zM21 21h-8.2a8.2 8.2 0 0 1 8.2 -8.2z"), lf("M12 8.4l3.6 3.6-3.6 3.6-3.6-3.6z", 1)],
    "chim": [lf("M12 3a9 9 0 0 0 0 18z"), ls("M12 3a9 9 0 0 1 0 18", 2.2, 1), ld(8.6, 10.5, 1.5, 1), ld(15.4, 10.5, 1.7, 1)],
    "dune": [ld(17, 6.5, 2.6, 1), lf("M2 20c3-1 5-9 8.5-9s4 6 6.500 6 3-2 5-2v5z"), ls("M4 7h5M6 4h4", 1.8, 1)],
    # group Ringing and feedback
    "ceiba": [ls("M12 21.5V12M12 12L6 6.5M12 12l6-5.5M12 15.5l-4.5-2.5M12 15.5l4.5-2.5", 2.2), ld(5, 5.5, 2.4, 1), ld(12, 6, 2.6, 1), ld(19, 5.5, 2.4, 1)],
    "obsid": [ls("M12 12L9.5 8.5L5 4M12 12l3-4L20 5.5M12 12l5 2.5 2.5 5M12 12l-1.5 4.5L12 21M12 12l-4.5.5L3 15", 2.2), ld(12, 12, 2.5, 1)],
    "serp": [ls("M9.5 5C5.5 6.2 3 9.5 3 13c0 4.7 4 8 9 8s9-3.5 9-8c0-2.3-1.1-4.2-2.7-5.6", 2.8), lf("M8.5 5.5C9.5 1.5 14 1.5 18 3.5L12.5 5.7L16.5 9C12.5 9.8 8.8 9 8.5 5.5Z", 1)],
    # creative devices, group G5
    "thrt": [lf("M2.5 12C6 6 9.5 5 12 7.2C14.5 5 18 6 21.5 12C18 17.500 15 19 12 19C9 19 6 17.500 2.5 12ZM6.2 12C9 14.6 10.500 15.2 12 15.2C13.5 15.2 15 14.6 17.8 12C15 10 13.5 10 12 11C10.500 10 9 10 6.2 12Z")],
}

# every effect is a brand of its own, so the plates differ: 0 dark with the mark in the colour, 1 the solid colour with
# a dark mark, 2 warm white with the mark in the dark colour
PLATE = {}
_order = [0, 1, 0, 2, 1, 0, 0, 2, 1, 0, 1, 0, 2]
for i, t in enumerate(L): PLATE[t] = _order[i % len(_order)]

def write_inc(path):
    out = ["// made by tools/native-app/make_fx_cards.py: do not edit by hand (change the drawings there and run it)",
           "// FXCARD(type, plate 0 dark 1 solid 2 light)  then its layers:",
           "// PIC / LOGO(stroke width, 0 = fill; colour; alpha; dashes 0 none 1 long 2 dots; path)"]
    for t in L:
        out.append(f'FXCARD("{t}", {PLATE[t]})')
        for w, col, a, dash, d in P[t]: out.append(f'PIC({w:.1f}f, {col}, {a:.2f}f, {dash}, "{d}")')
        for w, col, a, dash, d in L[t]: out.append(f'LOGO({w:.1f}f, {col}, {a:.2f}f, {dash}, "{d}")')
    with open(path, "w") as f: f.write("\n".join(out) + "\n")

def sheet(path, names):
    pc = ["#ff9a3c", "#e4e4e6", "#56575b", "#2d2e2f"]
    def lay(layers, cols):
        s = ""
        for w, col, a, dash, d in layers:
            da = ' stroke-dasharray="3 3"' if dash == 1 else ' stroke-dasharray="1.5 2.5"' if dash == 2 else ""
            s += (f'<path d="{d}" fill="{cols[col]}" fill-opacity="{a}"/>' if w == 0 else
                  f'<path d="{d}" fill="none" stroke="{cols[col]}" stroke-opacity="{a}" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"{da}/>')
        return s
    cells = ""
    for t in L:
        plate = (("#22180e", "#ff9a3c", "#e4e4e6"), ("#ff9a3c", "#2e1b0a", "#ffffff"), ("#ece8e0", "#8c5521", "#141516"))[PLATE[t]]
        cells += (f'<div style="width:100px;background:#252628;padding:5px"><svg width="90" height="52" viewBox="0 0 {W} {H}" style="background:#0e0f10;display:block">{lay(P[t], pc)}</svg>'
                  f'<div style="display:flex;align-items:center;gap:5px;margin-top:5px;font:600 11px Inter,Arial;color:#e4e4e6;white-space:nowrap;overflow:hidden">'
                  f'<svg width="16" height="16" viewBox="0 0 24 24" style="flex:none;background:{plate[0]}"><g transform="translate(3 3) scale(.75)">{lay(L[t], plate[1:])}</g></svg>{names.get(t, t)}</div></div>')
    with open(path + ".html", "w") as f:
        f.write(f'<html><body style="margin:0;background:#1e1f20"><div style="padding:16px;width:1180px;display:flex;flex-wrap:wrap;gap:6px">{cells}</div></body></html>')

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    missing = [t for t in L if t not in P] + [t for t in P if t not in L]
    if missing: sys.exit("a picture without a logo or a logo without a picture: " + " ".join(missing))
    write_inc(os.path.join(here, "..", "..", "native", "app", "devices", "fx_cards.inc"))
    if "--sheet" in sys.argv:
        import json
        cat = json.load(open(os.path.join(here, "..", "..", "native", "app", "devices", "catalog.json")))
        sheet(sys.argv[sys.argv.index("--sheet") + 1], {d["type"]: d["name"] for d in cat["fx"]})
    print(f"{len(L)} effect cards")
