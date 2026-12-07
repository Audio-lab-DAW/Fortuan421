#!/usr/bin/env python3
"""Task API row 8a (7 Dec 2026, speed row 8 'box reads into the read phase'): the live fix timer that draws the stereo fans behind the
track headers' pan dials (every 80 ms) read each header's box right after the previous header's writes (s1Mark's classes), so every
visible header forced its own page layout (style_trace: ~49 forced layouts a second, ~31 ms a second in the cloud). Now it reads all
the boxes first, then draws: one layout a tick. Same headers, same drawing. Re-runnable: python3 tools/perf/api/api08a.py [repo root]"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html'); s = open(f, encoding='utf-8').read()
if 'task API 8a' in s: print('already in'); sys.exit(0)
old = "const hr=H.getBoundingClientRect();\n for(const p of H.querySelectorAll('.lfpw')){const r=p.getBoundingClientRect();if(r.bottom<hr.top||r.top>hr.bottom||!r.width)continue;"
assert s.count(old) == 1, 'anchor'
new = "const hr=H.getBoundingClientRect(),PL=[];for(const p of H.querySelectorAll('.lfpw')){const r=p.getBoundingClientRect();if(!(r.bottom<hr.top||r.top>hr.bottom||!r.width))PL.push(p)}/* task API 8a: every box read before any write, so one layout a tick, not one per header */\n for(const p of PL){"
s = s.replace(old, new, 1)
open(f, 'w', encoding='utf-8').write(s); print('ok')
