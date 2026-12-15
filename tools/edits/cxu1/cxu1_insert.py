"""task CX-U1: put the Cortex block (cxu1_block.js) into index.html after the end of task GDB (inside the main script, after the physical
panel kit and the Voice browser group), and let the kit's Output box read its controls from r.gI (one small hook in phiPanel).
Re-running replaces the block; the phiPanel hook is skipped when already there.
  python3 tools/edits/cxu1/cxu1_insert.py [index.html]"""
import os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
BLK = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cxu1_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = open(IDX, encoding='utf-8').read()
A, Z = '/* ===== task CX-U1 (', '/* ===== end task CX-U1 ===== */\n'
if A in s:
    i = s.index(A); j = s.index(Z, i) + len(Z); s = s[:i] + s[j:]
ANCH = '/* ===== end task GDB ===== */\n'
assert s.count(ANCH) == 1, 'anchor'
s = s.replace(ANCH, ANCH + BLK)
OLD = "if(n==='glob')return box('glob',['mix'],['mode'],st,'Output',rb);"
NEW = "if(n==='glob'){const gi=r.gI||[['mix'],['mode']];return box('glob',gi[0],gi[1],st,'Output',rb)}/* task CX-U1: r.gI = the Output box's knobs and switches */"
if NEW not in s:
    assert s.count(OLD) == 1, 'phiPanel glob'
    s = s.replace(OLD, NEW)
open(IDX, 'w', encoding='utf-8').write(s)
print('task CX-U1 block inserted')
