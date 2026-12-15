"""task CX-U2: put the Cortex display block (cxu2_block.js) into index.html right after task CX-U1's block (run cxu1_insert.py first).
Re-running replaces the block.
  python3 tools/edits/cxu2/cxu2_insert.py [index.html]"""
import os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
BLK = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cxu2_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = open(IDX, encoding='utf-8').read()
A, Z = '/* ===== task CX-U2 (', '/* ===== end task CX-U2 ===== */\n'
if A in s:
    i = s.index(A); j = s.index(Z, i) + len(Z); s = s[:i] + s[j:]
ANCH = '/* ===== end task CX-U1 ===== */\n'
assert s.count(ANCH) == 1, 'anchor (run cxu1_insert.py first)'
s = s.replace(ANCH, ANCH + BLK)
open(IDX, 'w', encoding='utf-8').write(s)
print('task CX-U2 block inserted')
