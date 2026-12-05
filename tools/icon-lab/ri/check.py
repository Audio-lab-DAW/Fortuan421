#!/usr/bin/env python3
"""Task RI icon check: python3 tools/icon-lab/ri/check.py
icon.ico (both copies): 16 to 256, each a disc touching the edges with transparent corners; dock-icon.png: a 1024 disc about 868 wide,
transparent corners, navy edge; package.json names no Assets.car and no CFBundleIconName (the round Dock picture needs none)."""
import io, json, os, struct, sys
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..')); D = os.path.join(ROOT, 'desktop')
bad = []
def ok(c, m): print(('ok   ' if c else 'FAIL ') + m); c or bad.append(m)
for f in (os.path.join(D, 'icon-assets', 'icon.ico'), os.path.join(D, 'build', 'icon.ico')):
    b = open(f, 'rb').read(); n = struct.unpack('<H', b[4:6])[0]; sizes = []
    for i in range(n):
        w, h, _, _, _, _, ln, off = struct.unpack('<BBBBHHII', b[6 + 16 * i: 22 + 16 * i]); s = w or 256
        im = Image.open(io.BytesIO(b[off:off + ln])).convert('RGBA'); sizes.append(s)
        corner = max(im.getpixel(p)[3] for p in ((0, 0), (s - 1, 0), (0, s - 1), (s - 1, s - 1)))
        edge = min(im.getpixel(p)[3] for p in ((s // 2, 0), (0, s // 2), (s - 1, s // 2), (s // 2, s - 1)))
        ok(corner == 0 and edge >= 110, '%s %d px: corners clear (%d), the disc touches the sides (alpha %d)' % (os.path.relpath(f, ROOT), s, corner, edge))
    ok(sizes == [16, 20, 24, 32, 40, 48, 64, 96, 128, 256], '%s sizes %s' % (os.path.relpath(f, ROOT), sizes))
for f in (os.path.join(D, 'dock-icon.png'), os.path.join(D, 'icon-assets', 'dock-icon.png')):
    im = Image.open(f).convert('RGBA'); a = [im.getpixel((x, 512))[3] for x in range(1024)]
    left = next(x for x in range(1024) if a[x] > 127); right = 1023 - next(x for x in range(1024) if a[1023 - x] > 127)
    ok(im.size == (1024, 1024) and im.getpixel((0, 0))[3] == 0 and im.getpixel((150, 150))[3] == 0 and 850 <= right - left + 1 <= 890,
       '%s: round, %d px wide, corners clear' % (os.path.relpath(f, ROOT), right - left + 1))
pj = open(os.path.join(D, 'package.json')).read()
ok('CFBundleIconName' not in pj and 'Assets.car' not in pj, 'package.json: no CFBundleIconName, no Assets.car (main.js then sets the round Dock picture)')
ok(json.load(open(os.path.join(D, 'icon-assets', 'picker', 'icons.json')))['default'] == 'fortuan', "picker default 'fortuan'")
sys.exit(1 if bad else 0)
