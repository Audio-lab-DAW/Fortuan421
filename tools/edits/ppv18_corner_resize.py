# task PPV 18 (Ilja, 12 Dec 2026, 18:16): a corner drag of the Push window flipped between two sizes about 20 times a second. The corner
# picked width or height by comparing both to the last fitted scale, which changes every frame, so the pick flipped back and forth.
# Now a corner uses the point of the window's own shape nearest the mouse (a pure function of the drag), so it moves smoothly.
# Edits tools/edits/ppv_block.js and index.html in place.  python3 tools/edits/ppv18_corner_resize.py index.html
import sys, os
old = "let s=hz&&!vt?sw:vt&&!hz?sh:(Math.abs(sw-s0)>=Math.abs(sh-s0)?sw:sh);"
new = "let s=hz&&!vt?sw:vt&&!hz?sh:(sw*P1P_DW*P1P_DW+sh*DH*DH)/(P1P_DW*P1P_DW+DH*DH);/* PPV 18: a corner = nearest point of the shape, never flips */"
for p in [os.path.join(os.path.dirname(os.path.abspath(__file__)), 'ppv_block.js'), sys.argv[1]]:
    s = open(p, encoding='utf-8').read()
    if new in s: print('already', p); continue
    assert s.count(old) == 1, p
    open(p, 'w', encoding='utf-8').write(s.replace(old, new)); print('ok', p)
