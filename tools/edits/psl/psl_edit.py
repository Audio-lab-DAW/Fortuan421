#!/usr/bin/env python3
"""Task PSL (16 Dec 2026): Mixer pan screens are cut out of the light engine's flat grain (no texture inside the screen). Idempotent."""
import sys, os
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
A = "for(const cv of fx.querySelectorAll('canvas')){if(room.cull&&cv.closest(room.cull))continue;const r=cv.getBoundingClientRect();if(r.width>3&&r.height>3)scr.push"
B = A.replace("fx.querySelectorAll('canvas')", "fx.querySelectorAll('canvas,.mxp[data-k=\"hp\"]')")
if B in s: print('task PSL already applied')
else:
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, B); open(P, 'w', encoding='utf-8').write(s); print('task PSL applied')
