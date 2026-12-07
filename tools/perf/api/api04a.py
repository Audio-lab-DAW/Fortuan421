#!/usr/bin/env python3
"""Task API row 4a (7 Dec 2026, speed row 4 'no forced restyle at the start of an arrangement redraw'): frame0 wrote the
arrangement's sub-pixel shift (SUBPX, arr.style.transform) right before drawArr, whose first canvas font set then forced a
style recalculation for it. Now the shift is written after the drawing block (same frame, same picture on screen).
Re-runnable: python3 tools/perf/api/api04a.py [repo root]"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html'); s = open(f, encoding='utf-8').read()
if 'task API 4a' in s: print('already in'); sys.exit(0)
old = "  if(SUBPX!==SUBAP){SUBAP=SUBPX;arr.style.transform=SUBPX?`translate3d(${(-SUBPX).toFixed(3)}px,0,0)`:''}\n"
assert s.count(old) == 1, 'anchor'
s = s.replace(old, "  if(SUBPX!==SUBAP){SUBAP=SUBPX;API4T=1}/* task API 4a: SUBAP now (the playhead reads it), the style after the drawing */\n", 1)
a2 = "dsT1Tick(b)}}\n"
assert s.count(a2) == 1, 'anchor2'
a3 = "let FRN=0,LFR=0,SUBPX=0,SUBAP=0,"
assert s.count(a3) == 1, 'anchor3'
s = s.replace(a3, "let API4T=0;" + a3, 1)
s = s.replace(a2, "dsT1Tick(b)}}/* task API 4a: the shift written after the drawing, so drawArr's font set forces no restyle */if(API4T){API4T=0;arr.style.transform=SUBPX?`translate3d(${(-SUBPX).toFixed(3)}px,0,0)`:''}\n", 1)
open(f, 'w', encoding='utf-8').write(s); print('ok')
