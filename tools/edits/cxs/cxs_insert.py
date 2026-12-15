"""task CXS: put the Cortex model store block (cxs_block.js) into index.html right after the end of task CX-U1.
Re-running replaces the block.   python3 tools/edits/cxs/cxs_insert.py [index.html]"""
import os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
BLK = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cxs_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = open(IDX, encoding='utf-8').read()
A, Z = '/* ===== task CXS (', '/* ===== end task CXS ===== */\n'
if A in s:
    i = s.index(A); j = s.index(Z, i) + len(Z); s = s[:i] + s[j:]
ANCH = '/* ===== end task CX-U1 ===== */\n'
assert s.count(ANCH) == 1, 'anchor'
s = s.replace(ANCH, ANCH + BLK)
open(IDX, 'w', encoding='utf-8').write(s)
print('task CXS block inserted')
