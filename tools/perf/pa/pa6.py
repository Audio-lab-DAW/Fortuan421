#!/usr/bin/env python3
"""Task PA 6: Center and Stay follow redraw the arrangement less often; the compositor carries the movement in between.
Before: frame0 put the view on the device-pixel grid every frame (V.x rounded to the nearest device pixel) and moved the
canvas by the rest (SUBPX, a translate3d of at most half a device pixel). So every frame in which the playhead crossed a
device pixel was a full arrangement draw: at 240 Hz and the user's zoom about every second frame.
Now (paFollowX): the drawn view stays where it is while the true view is within PAFX.h device pixels (1.5) of it, and the
canvas is moved by the difference with the same transform (the playhead layer already allows for it). When it is further,
the view jumps ahead to the grid point that puts it (h - 0.5) pixels in front, so the next full draw comes after about
2.5 device pixels of travel instead of 1. Content moves exactly as before (the transform is the true position);
things pinned to the window inside the canvas (sticky clip names, the scale bar) may sit up to 1.5 device pixels off
instead of 0.5. A jump (start, seek, more than 8 px) snaps as before. PAFX.h=0 switches it off.
Re-runnable:  python3 tools/perf/pa/pa6.py [repo root]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PA 6)' in s:
    print('already in'); sys.exit(0)
for nm in ('PAFX', 'paFollowX'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'

a = "V.x=Math.round(ex*V.ppb*d)/(V.ppb*d);clampV();SUBPX=V.x===Math.round(ex*V.ppb*d)/(V.ppb*d)?(ex-V.x)*V.ppb:0"
assert s.count(a) == 1, 'anchor frame0 follow'
s = s.replace(a, "V.x=paFollowX(ex,d);clampV();SUBPX=V.x===PAFX.nx?(ex-V.x)*V.ppb:0", 1)

a = "function frame0(now){"
assert s.count(a) == 1, 'anchor frame0'
s = s.replace(a,
  "/* (task PA 6) Center and Stay follow: the drawn view (V.x) stays put while the true view ex is within PAFX.h device pixels of it;\n"
  "   frame0 moves the canvas by the rest (SUBPX, translate3d), so the arrangement is drawn again about every 2.5 device pixels of travel\n"
  "   instead of every pixel. A step further jumps ahead by (h - 0.5) px; a jump of more than 8 px snaps as before. PAFX.h=0: off. */\n"
  "const PAFX={h:1.5,nx:NaN,keep:0,step:0};\n"
  "function paFollowX(ex,d){const q=V.ppb*d,cx=V.x,g=v=>Math.round(v*q)/q,off=(ex-cx)*q,on=PAFX.h>.5&&isFinite(off)&&Math.abs(cx*q-Math.round(cx*q))<1e-6;let nx;\n"
  "  if(on&&Math.abs(off)<=PAFX.h){nx=cx;PAFX.keep++}else if(on&&Math.abs(off)<PAFX.h+8){nx=g(ex+Math.sign(off)*(PAFX.h-.5)/q);PAFX.step++}else nx=g(ex);\n"
  "  PAFX.nx=nx;return nx}\n"
  + a, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok')
