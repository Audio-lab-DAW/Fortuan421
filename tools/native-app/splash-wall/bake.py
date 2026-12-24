#!/usr/bin/env python3
"""Bakes a hieroglyph wall into the three light pictures the splash mixes (native/app/frame/wall.cpp). See README.md."""
import argparse, inspect, sys, textwrap

ap = argparse.ArgumentParser()
ap.add_argument('--tools', required=True, help='folder with engine.py, glyphs.py and styles.py of the hieroglyph art')
ap.add_argument('code', help='the wall, for example T1')
ap.add_argument('out', help='native/app/res/splash')
ap.add_argument('--layout', type=int, default=1280, help='width the signs were chosen at (M1 is 1280)')
ap.add_argument('--width', type=int, default=1920)
ap.add_argument('--quality', type=int, default=88)
a = ap.parse_args()
sys.path.insert(0, a.tools)
import numpy as np
from PIL import Image
import PIL.ImageDraw as ID
import engine, glyphs as G
from styles import STYLES, F32

# signs are chosen by their size in pixels: choose them at the clip's size, then draw the same ones at the wanted size
made = {}
real = G.font_glyph
def remember(ch, size):
    m = real(ch, size)
    made[id(m)] = (ch, size)
    return m
G.font_glyph = remember
reallogo = G.logo
def logo(width, part='all', dots=False):
    m = reallogo(width, part, dots)
    made[id(m)] = (None, width, part, dots)
    return m
G.logo = logo
puts, logos = [], []
oput, oplogo = engine.Layout.put, engine.Layout.put_logo
def put(self, m, x, y, layer='gl'):
    puts.append((made[id(m)], x + m.shape[1] / 2, y + m.shape[0] / 2, layer)); oput(self, m, x, y, layer)
def put_logo(self, cx, cy, width, dots=False):
    logos.append((cx, cy, width, dots)); oplogo(self, cx, cy, width, dots)
engine.Layout.put, engine.Layout.put_logo = put, put_logo
rules = []
W0, H0 = a.layout, a.layout * 9 // 16
_, _, fn = STYLES[a.code]
ol = ID.ImageDraw.line
def line(self, xy, fill=None, width=0, joint=None):
    rules.append((xy, width)); return ol(self, xy, fill, width, joint)
engine.ImageDraw.ImageDraw.line = line
lay0, P = fn(W0, H0)
ID.ImageDraw.line = ol
rules0 = [r for r in rules if len(r[0]) == 2 and r[0][0][0] == r[0][1][0] and r[0][1][1] - r[0][0][1] > 20]
engine.Layout.put, engine.Layout.put_logo = oput, oplogo
k = a.width / W0
W, H = a.width, a.width * 9 // 16
L = engine.Layout(W, H, np.random.default_rng(1))
for cx, cy, w, d in logos: L.put_logo(cx * k, cy * k, round(w * k), d)
for g, cx, cy, layer in puts:
    m = reallogo(round(g[1] * k), g[2], g[3]) if g[0] is None else real(g[0], round(g[1] * k))
    L.put(m, cx * k - m.shape[1] / 2, cy * k - m.shape[0] / 2, layer)
im = Image.new('L', (W, H), 0); d = ID.Draw(im)
for (p, q), w in rules0: d.line([(p[0] * k, p[1] * k), (q[0] * k, q[1] * k)], fill=255, width=max(2, round(w * k)))
engine.stamp(L.rule, np.asarray(im, dtype=F32) / 255, 0, 0)

# the engine's shade() up to its tone curve: the plain light, so that the torch, the cartouche and the signs come apart
src = textwrap.dedent(inspect.getsource(engine.Scene.shade))
cut = src.index('    out = 1 - np.exp(')
ns = engine.__dict__
exec(src[:cut] + "    return out * P['expo']\n", ns)
linear = ns['shade']
S = engine.Scene(L, dict(P, motes=0))
def x(glow, signs, reach=1.0):
    S.P['glyph_glow'] = P.get('glyph_glow') if signs else None
    return linear(S, 0, dict(glow=glow, reach=reach))
torch = x(0, False)
lamp = np.clip(x(1, False) - torch, 0, None)
sign = np.clip(x(1, True, 1.8) - torch - lamp, 0, None)
enc = lambda v, c=1.0: Image.fromarray((np.clip(1 - np.exp(-v * c), 0, 1) ** (1 / 2.2) * 255 + 0.5).astype(np.uint8))
for n, v, c in (('torch', torch, 1), ('lamp', lamp, .5), ('signs', sign, 1)):
    enc(v, c).save(f'{a.out}/wall-{n}.jpg', quality=a.quality, optimize=True, subsampling=2)
    print(n, 'max', float(v.max()))
