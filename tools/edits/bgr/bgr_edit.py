#!/usr/bin/env python3
"""task BGR: the background rules (behind = 30 fps in even steps, minimised = no frames, no freeze while playing or with a controller,
no App Nap while away). Idempotent: python3 tools/edits/bgr/bgr_edit.py [index.html]. The block goes at the end of the app's main block,
after task BMK's block."""
import sys, pathlib
here = pathlib.Path(__file__).resolve().parent
p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else here.parents[2] / 'index.html')
s = p.read_text()
START, END = '/* ===== task BGR (Ilja, 13 Dec 2026', '/* ===== end task BGR ===== */\n'
if START in s:
    a = s.index(START); b = s.index(END, a) + len(END)
    s = s[:a] + s[b:]
anchor = "}\n\n{const u=document.querySelector('#bUndo')"
if s.count(anchor) != 1:
    sys.exit('main block end anchor missing')
blk = (here / 'bgr_block.js').read_text()
if not blk.endswith('\n'):
    blk += '\n'
s = s.replace(anchor, blk + anchor)
p.write_text(s)
print('task BGR applied')
