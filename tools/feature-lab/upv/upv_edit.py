#!/usr/bin/env python3
"""task UPV: insert tools/feature-lab/upv/upv_block.js into index.html before the PX 1a block (after UPD2 b and ASU), and
switch the remaining MiB size texts of the update windows to exact decimal MB. Idempotent."""
import pathlib, sys
root = pathlib.Path(__file__).resolve().parents[3]
f = root / 'index.html'; s = f.read_text()
blk = (root / 'tools/feature-lab/upv/upv_block.js').read_text().rstrip('\n') + '\n'
a, b = '/* ===== task UPV', '/* ===== end of task UPV ===== */\n'
if a in s:
    i = s.index(a); j = s.index(b, i) + len(b); s = s[:i] + blk + s[j:]
else:
    anchor = '/* ===== (task PX 1a) the frame scheduler'
    if anchor not in s: sys.exit('anchor missing')
    s = s.replace(anchor, blk + anchor, 1)
R = [
  ("MB=x=>((+x||0)/1048576).toFixed(0)", "MB=x=>((+x||0)/1e6).toFixed(2)"),
  ("'Downloading the full update: '+pc+'% ('+((I.got||0)/1048576).toFixed(0)+' of '+((I.size||0)/1048576).toFixed(0)+' MB)", "'Downloading the full update: '+pc+'% ('+((I.got||0)/1e6).toFixed(2)+' of '+((I.size||0)/1e6).toFixed(2)+' MB)"),
  ("(b.size?' ('+(b.size/1048576).toFixed(0)+' MB)':'')", "(b.size?' ('+(b.size/1e6).toFixed(2)+' MB)':'')"),
]
for x, y in R:
    if y in s: continue
    if s.count(x) != 1: sys.exit('size anchor not unique: ' + x[:50])
    s = s.replace(x, y)
f.write_text(s); print('ok')
