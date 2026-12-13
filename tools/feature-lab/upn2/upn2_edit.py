#!/usr/bin/env python3
"""task UPN2: insert upn2_block.js into index.html right after the end of the UPV block. Idempotent."""
import pathlib, sys
root = pathlib.Path(__file__).resolve().parents[3]
f = root / 'index.html'; s = f.read_text()
blk = (root / 'tools/feature-lab/upn2/upn2_block.js').read_text().rstrip('\n') + '\n'
a, b = '/* ===== task UPN2', '/* ===== end of task UPN2 ===== */\n'
if a in s:
    i = s.index(a); j = s.index(b, i) + len(b); s = s[:i] + blk + s[j:]
else:
    e = '/* ===== end of task UPV ===== */\n'
    if s.count(e) != 1: sys.exit('anchor missing')
    s = s.replace(e, e + blk, 1)
f.write_text(s); print('ok')
