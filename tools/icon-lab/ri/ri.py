#!/usr/bin/env python3
"""Task RI (round icon, 5 Dec 2026). The user: "I want the logo to be as big as possible without it looking weird", a full-size circle
like Orion's in the Dock, and on Windows a transparent background with the circle touching the sides.
The Fortuan marks (tools/icon-lab/fortuan/geom.py: gold dot, white ring, faint middle and outer rings, white arcs) on a navy DISC instead
of the rounded square. The marks keep their proportions to the disc (the disc takes the old tile's side as its diameter).

Writes:
  desktop/dock-icon.png, desktop/icon-assets/dock-icon.png   1024, the disc DISC px wide, transparent corners: the Mac Dock picture the
      app sets while it runs (main.js applyIcon; macOS draws a picture set at run time as given, the bundle icon is always a squircle)
  desktop/icon-assets/icon.ico, desktop/build/icon.ico        16 to 256, the disc edge to edge, transparent corners, 16 to 32 pixel-fitted
      (the app, the taskbar, the Start menu, the shortcuts, the installer and the uninstaller all take build/icon.ico)
  desktop/icon-assets/fortuan/round-<n>.png                   the disc edge to edge at every size (16 to 1024)
  desktop/icon-assets/picker/fortuan.png, thumb/fortuan.png, small/fortuan-16|32|48.png   the picker's default, round
  tools/icon-lab/ri/previews/*.png                            the check pictures (see previews())
icon.icns (Finder, Launchpad, the Dock while the app is closed) stays task RN's navy squircle: macOS 26 and 27 put any bundle icon that
is not a full squircle on a grey plate, shrunk. doc.* (song files) unchanged.
Run: python3 tools/icon-lab/ri/ri.py   (Pillow, rsvg-convert)"""
import io, os, struct, subprocess, sys
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'icon-lab', 'fortuan'))
import geom
D = os.path.join(ROOT, 'desktop'); IA = os.path.join(D, 'icon-assets'); PK = os.path.join(IA, 'picker'); FT = os.path.join(IA, 'fortuan')
PV = os.path.join(HERE, 'previews')
DISC = 868 / 1024   # the Dock disc's diameter on the 1024 canvas (Apple's squircle is 824): a circle needs about 5 % more to look as big
                    # as the square icons beside it (it has 21 % less area than a square of the same width); edge to edge (1024) looks swollen


def svg(size, diam, cx=None, cy=None, stroke=None, r=None, dot=None, grey=geom.GREY_A, mark=None):
    """The disc of diameter `diam` centred on a transparent `size` canvas, the marks scaled to it (mark = the old tile's side)."""
    cx = size / 2 if cx is None else cx; cy = size / 2 if cy is None else cy
    S = (diam if mark is None else mark) * geom.MARK   # task LOGO-XL: the marks reach the disc's edge
    sw = stroke if stroke is not None else geom.STROKE * S
    ri, rm, ro = r if r is not None else (geom.R_IN * S, geom.R_MID * S, geom.R_OUT * S)
    dr = dot if dot is not None else geom.DOT_R * S
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">' % (size, size, size, size),
         '<circle cx="%.3f" cy="%.3f" r="%.3f" fill="%s"/>' % (cx, cy, diam / 2, geom.TILE),
         '<g fill="none" stroke-width="%.3f">' % sw,
         '<circle cx="%.3f" cy="%.3f" r="%.3f" stroke="#fff" stroke-opacity="%.3f"/>' % (cx, cy, rm, grey),
         '<circle cx="%.3f" cy="%.3f" r="%.3f" stroke="#fff" stroke-opacity="%.3f"/>' % (cx, cy, ro, grey),
         '<circle cx="%.3f" cy="%.3f" r="%.3f" stroke="#fff"/>' % (cx, cy, ri),
         '<path d="%s" stroke="#fff" stroke-linecap="round"/>' % geom.arc_path(cx, cy, rm, *geom.MID_ARC),
         '<path d="%s" stroke="#fff" stroke-linecap="round"/>' % geom.arc_path(cx, cy, ro, *geom.OUT_ARC),
         '</g>', '<circle cx="%.3f" cy="%.3f" r="%.3f" fill="%s"/>' % (cx, cy, dr, geom.GOLD), '</svg>']
    return '\n'.join(o) + '\n'


def render(code, px):
    return subprocess.run(['rsvg-convert', '-w', str(px), '-h', str(px)], input=code.encode(), stdout=subprocess.PIPE, check=True).stdout


# Edge to edge at each Windows size; 16 to 32 fitted to the pixel grid (ring centres on pixel centres for odd strokes, whole-pixel strokes).
# Task LOGO-XL: the outer ring now reaches the edge at every size.
FIT = {16: dict(stroke=1.0, r=(3.5, 5.5, 7.5), dot=1.4, grey=0.16),
       20: dict(stroke=1.0, r=(3.5, 6.5, 9.5), dot=1.7, grey=0.16),
       24: dict(stroke=1.6, r=(4.6, 7.6, 10.8), dot=1.9, grey=0.16),
       32: dict(stroke=2.0, r=(6.0, 10.0, 14.0), dot=2.3, grey=0.16)}


def full(px):
    return render(svg(px, px, **FIT.get(px, {})), px)


def ico(imgs):
    hdr = struct.pack('<HHH', 0, 1, len(imgs)); off = 6 + 16 * len(imgs); ent = b''
    for s, d in imgs:
        ent += struct.pack('<BBBBHHII', s % 256, s % 256, 0, 0, 1, 32, len(d), off); off += len(d)
    return hdr + ent + b''.join(d for _, d in imgs)


def save(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True); open(path, 'wb').write(data)


def main():
    sizes = (16, 20, 24, 32, 40, 48, 64, 96, 128, 256, 512, 1024)
    F = {n: full(n) for n in sizes}
    for n in sizes: save(os.path.join(FT, 'round-%d.png' % n), F[n])
    save(os.path.join(HERE, 'fortuan-round.svg'), svg(1024, 1024).encode())
    # Windows: one .ico, every size edge to edge
    w = ico([(s, F[s]) for s in (16, 20, 24, 32, 40, 48, 64, 96, 128, 256)])
    for p in (os.path.join(IA, 'icon.ico'), os.path.join(D, 'build', 'icon.ico')): save(p, w)
    # Mac Dock picture (set at run time): the disc DISC wide on 1024
    dock = render(svg(1024, 1024 * DISC), 1024)
    for p in (os.path.join(D, 'dock-icon.png'), os.path.join(IA, 'dock-icon.png')): save(p, dock)
    # the picker: 512 with the 50 px margin main.js crops for Windows (so the disc touches the edge there), thumb and small edge to edge
    save(os.path.join(PK, 'fortuan.png'), render(svg(512, 412), 512))
    save(os.path.join(PK, 'thumb', 'fortuan.png'), F[128])
    for n in (16, 32, 48): save(os.path.join(PK, 'small', 'fortuan-%d.png' % n), F[n])
    previews(F, dock)
    print('RI: icon.ico %d bytes (10 sizes), dock-icon.png disc %d of 1024, picker, %d round pictures, previews in %s' % (len(w), round(1024 * DISC), len(sizes), PV))


def im(b): return Image.open(io.BytesIO(b)).convert('RGBA')


def squircle(px, frac=824 / 1024, fill=(200, 200, 205, 255)):
    """A stand-in for a square Dock icon (Cubase, Logic): Apple's squircle approximated by a superellipse, n = 5."""
    s = int(px * 4); a = Image.new('L', (s, s), 0); half = s * frac / 2; c = s / 2
    pts = []
    import math
    for i in range(720):
        t = 2 * math.pi * i / 720; ct, st = math.cos(t), math.sin(t)
        pts.append((c + half * (abs(ct) ** 0.4) * (1 if ct >= 0 else -1), c + half * (abs(st) ** 0.4) * (1 if st >= 0 else -1)))
    ImageDraw.Draw(a).polygon(pts, fill=255); a = a.resize((px, px), Image.LANCZOS)
    o = Image.new('RGBA', (px, px), fill); o.putalpha(a); return o


def disc(px, frac, fill):
    s = px * 4; a = Image.new('L', (s, s), 0); r = s * frac / 2
    ImageDraw.Draw(a).ellipse((s / 2 - r, s / 2 - r, s / 2 + r, s / 2 + r), fill=255); a = a.resize((px, px), Image.LANCZOS)
    o = Image.new('RGBA', (px, px), fill); o.putalpha(a); return o


def previews(F, dock):
    os.makedirs(PV, exist_ok=True)
    big = im(dock)
    bundle = im(open(os.path.join(FT, 'AppIcon-1024.png'), 'rb').read()) if os.path.exists(os.path.join(FT, 'AppIcon-1024.png')) else None
    # 1) Mac Dock row at 16, 32, 128, 512, 1024: a squircle app (grey, like Logic or Cubase), Orion-size disc (purple, 824 = the squircle's
    #    width), the new Fortuan disc, and the closed-app bundle icon (task RN's squircle) — on a light and a dark Dock
    for bgname, bg in (('light', (236, 236, 240, 255)), ('dark', (38, 38, 44, 255))):
        rows = []
        for n in (16, 32, 128, 512, 1024):
            pad = max(4, n // 8)
            cells = [squircle(n), disc(n, 824 / 1024, (122, 74, 220, 255)), big.resize((n, n), Image.LANCZOS)]
            if bundle is not None: cells.append(bundle.resize((n, n), Image.LANCZOS))
            row = Image.new('RGBA', (len(cells) * (n + pad) + pad, n + 2 * pad), bg)
            for i, c in enumerate(cells): row.alpha_composite(c, (pad + i * (n + pad), pad))
            rows.append(row)
            row.save(os.path.join(PV, 'mac-%d-%s.png' % (n, bgname)))
        W = max(r.width for r in rows[:4]); H = sum(r.height for r in rows[:4])
        sheet = Image.new('RGBA', (W, H), bg); y = 0
        for r in rows[:4]: sheet.alpha_composite(r, (0, y)); y += r.height
        sheet.save(os.path.join(PV, 'mac-sheet-%s.png' % bgname))
    # 2) Windows ico at 16, 32, 48, 256 on light and dark, each at 1x and blown up 8x (16, 32) or 4x (48) nearest-neighbour to see the pixels
    for bgname, bg in (('light', (243, 243, 243, 255)), ('dark', (32, 32, 32, 255))):
        cells = []
        for n in (16, 32, 48, 256):
            a = im(F[n]); k = {16: 8, 32: 6, 48: 4, 256: 1}[n]
            cells.append(a.resize((n * k, n * k), Image.NEAREST))
        W = sum(c.width for c in cells) + 20 * (len(cells) + 1); H = max(c.height for c in cells) + 40
        s = Image.new('RGBA', (W, H), bg); x = 20
        for c in cells: s.alpha_composite(c, (x, 20)); x += c.width + 20
        s.save(os.path.join(PV, 'win-%s.png' % bgname))
        # actual size taskbar strip
        t = Image.new('RGBA', (20 + 4 * 60, 60), bg); x = 14
        for n in (16, 24, 32, 48):
            t.alpha_composite(im(F[n]), (x, (60 - n) // 2)); x += n + 16
        t.save(os.path.join(PV, 'win-actual-%s.png' % bgname))


if __name__ == '__main__':
    main()
