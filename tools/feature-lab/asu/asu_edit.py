#!/usr/bin/env python3
"""task ASU: insert asu_block.js into index.html right after task UPD's block (idempotent: an earlier copy is replaced)."""
import pathlib, re, sys
root = pathlib.Path(__file__).resolve().parents[3]
idx = root / 'index.html'
s = idx.read_text()
blk = (pathlib.Path(__file__).with_name('asu_block.js')).read_text().rstrip('\n') + '\n'
s = re.sub(r"/\* ===== task ASU \(Ilja.*?/\* ===== end of task ASU ===== \*/\n", '', s, flags=re.S)
anchor = "#cdlg .cdi[hidden]{display:none!important}'/* task UPDQ */;document.head.appendChild(st)}\n"
if s.count(anchor) != 1:
    sys.exit('anchor not found once')
s = s.replace(anchor, anchor + blk)
idx.write_text(s)
print('ASU block inserted')
