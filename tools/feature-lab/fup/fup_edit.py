#!/usr/bin/env python3
"""task FUP: insert tools/feature-lab/fup/fup_block.js into index.html right after the task UPV block. Idempotent."""
import pathlib, sys
root = pathlib.Path(__file__).resolve().parents[3]
f = root / 'index.html'; s = f.read_text()
blk = (root / 'tools/feature-lab/fup/fup_block.js').read_text().rstrip('\n') + '\n'
a, b = '/* ===== task FUP', '/* ===== end of task FUP ===== */\n'
if a in s:
    i = s.index(a); j = s.index(b, i) + len(b); s = s[:i] + blk + s[j:]
else:
    anchor = '/* ===== end of task UPV ===== */\n'
    if s.count(anchor) != 1: sys.exit('anchor missing')
    s = s.replace(anchor, anchor + blk, 1)
f.write_text(s); print('ok')
