"""Task RN (5 Dec 2026): the Fortuan 4:2:1 app icon, redrawn as a vector from the user's reference picture docs/brand/fortuan-app-icon.png
(a navy rounded square, a gold centre dot inside a white ring, faint grey middle and outer rings, a thick white arc on the right of the
middle ring and a quarter arc on the outer ring). Every size is made from these numbers (ship.py); compare.py overlays it on the picture.
All lengths are fractions of the tile's side S (measured on the 141 px tile of the picture)."""
TILE = '#1a1f3f'        # the picture's tile, flat
GOLD = '#e2c85e'        # the centre dot
WHITE = '#ffffff'
GREY_A = 0.13           # the faint rings: white at 13 % over the tile (#383c58 in the picture)
DOT_R = 0.0500
R_IN, R_MID, R_OUT = 0.1530, 0.2480, 0.3460   # fitted to the picture (compare.py)
STROKE = 0.0500
CORNER = 0.2000         # corner radius of the tile
MID_ARC = (-90, 90)     # degrees, 0 = right, counter-clockwise: the right half of the middle ring
OUT_ARC = (0, 90)       # the top right quarter of the outer ring
# Task LOGO-XL (10 Dec 2026): Ilja wants the white circles as big as possible, reaching the edge of the tile. Every mark (rings, strokes,
# the dot) is scaled by MARK so the outer ring's outer edge sits at EDGE of the tile's side from the centre (0.5 = touching the edge;
# before: R_OUT + STROKE / 2 = 0.371). The numbers above stay the fit to the reference picture (compare.py uses MARK = 1).
EDGE = 0.470
MARK = EDGE / (R_OUT + STROKE / 2)
import math

def arc_path(cx, cy, r, a0, a1):
    p0 = (cx + r * math.cos(math.radians(a0)), cy - r * math.sin(math.radians(a0)))
    p1 = (cx + r * math.cos(math.radians(a1)), cy - r * math.sin(math.radians(a1)))
    large = 1 if (a1 - a0) % 360 > 180 else 0
    return 'M%.3f %.3f A%.3f %.3f 0 %d 0 %.3f %.3f' % (p0[0], p0[1], r, r, large, p1[0], p1[1])

def svg(size, tile_frac=824 / 1024, tile=True, bg=None, S=None, cx=None, cy=None, stroke=None, r=None, dot=None, corner=None, grey=GREY_A):
    """A square picture of `size` px. tile_frac: the tile's side over the canvas (824/1024 = Apple's grid; 1.0 = edge to edge).
    tile=False draws only the marks (the Icon Composer layer). The keyword overrides are for the pixel-fitted small sizes."""
    S = S if S is not None else size * tile_frac
    cx = cx if cx is not None else size / 2
    cy = cy if cy is not None else size / 2
    M = S * MARK
    sw = stroke if stroke is not None else STROKE * M
    ri, rm, ro = r if r is not None else (R_IN * M, R_MID * M, R_OUT * M)
    dr = dot if dot is not None else DOT_R * M
    cr = corner if corner is not None else CORNER * S
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">' % (size, size, size, size)]
    if bg: o.append('<rect width="%d" height="%d" fill="%s"/>' % (size, size, bg))
    if tile: o.append('<rect x="%.3f" y="%.3f" width="%.3f" height="%.3f" rx="%.3f" fill="%s"/>' % (cx - S / 2, cy - S / 2, S, S, cr, TILE))
    o.append('<g fill="none" stroke-width="%.3f">' % sw)
    o.append('<circle cx="%.3f" cy="%.3f" r="%.3f" stroke="%s" stroke-opacity="%.3f"/>' % (cx, cy, rm, WHITE, grey))
    o.append('<circle cx="%.3f" cy="%.3f" r="%.3f" stroke="%s" stroke-opacity="%.3f"/>' % (cx, cy, ro, WHITE, grey))
    o.append('<circle cx="%.3f" cy="%.3f" r="%.3f" stroke="%s"/>' % (cx, cy, ri, WHITE))
    o.append('<path d="%s" stroke="%s" stroke-linecap="round"/>' % (arc_path(cx, cy, rm, *MID_ARC), WHITE))
    o.append('<path d="%s" stroke="%s" stroke-linecap="round"/>' % (arc_path(cx, cy, ro, *OUT_ARC), WHITE))
    o.append('</g>')
    o.append('<circle cx="%.3f" cy="%.3f" r="%.3f" fill="%s"/>' % (cx, cy, dr, GOLD))
    o.append('</svg>')
    return '\n'.join(o) + '\n'
