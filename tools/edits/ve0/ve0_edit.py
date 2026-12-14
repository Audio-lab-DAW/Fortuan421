#!/usr/bin/env python3
"""task VE0 (Ilja, 14 Dec 2026): value engine harness and counters (docs/perf/value-engine-design.md, section 4, VE0).
Appends the block ve0_block.js at the end of the app's main block. Idempotent: python3 tools/edits/ve0/ve0_edit.py [index.html]
Switch: UI.ve (default off; UI.ve=true or VE_HOOKS.enable() turns the counters on)."""
import sys, pathlib
here = pathlib.Path(__file__).resolve().parent
p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else here.parents[2] / 'index.html')
s = p.read_text(encoding='utf-8')
START, END = '/* ===== task VE0 (', '/* ===== end task VE0 ===== */\n'
if START in s:
    a = s.index(START); b = s.index(END, a) + len(END); s = s[:a] + s[b:]
anchor = "}\n\n{const u=document.querySelector('#bUndo')"
if s.count(anchor) != 1:
    sys.exit('main block end anchor missing')
blk = (here / 've0_block.js').read_text(encoding='utf-8')
s = s.replace(anchor, blk + anchor)
p.write_text(s, encoding='utf-8')
print('task VE0 applied')
