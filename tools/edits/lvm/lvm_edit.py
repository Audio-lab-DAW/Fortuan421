#!/usr/bin/env python3
"""Task LVM: insert the Live mode block (lvm_block.js) at the end of the main app block. Re-runnable on fresh main."""
import os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
p = os.path.join(ROOT, 'index.html'); s = open(p, encoding='utf-8').read()
blk = open(os.path.join(HERE, 'lvm_block.js'), encoding='utf-8').read().rstrip('\n')
if '/* ===== task LVM' in s:
    s = re.sub(r'/\* ===== task LVM.*?/\* ===== end of task LVM ===== \*/', lambda m: blk, s, count=1, flags=re.S)
else:
    a = '/* ===== end of task CRP ===== */\n}'
    assert s.count(a) == 1, 'anchor'
    s = s.replace(a, '/* ===== end of task CRP ===== */\n' + blk + '\n}', 1)
open(p, 'w', encoding='utf-8').write(s); print('LVM block in')
