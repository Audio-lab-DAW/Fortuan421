"""task RV-U1: put the Synapse block (rvu1_block.js) into index.html after the end of task CX-U2 (the Cortex family, inside the main script,
after the physical panel kit). Re-running replaces the block.
  python3 tools/edits/rvu1/rvu1_insert.py [index.html]"""
import os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
BLK = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'rvu1_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = open(IDX, encoding='utf-8').read()
A, Z = '/* ===== task RV-U1 (', '/* ===== end task RV-U1 ===== */\n'
if A in s:
    i = s.index(A); j = s.index(Z, i) + len(Z); s = s[:i] + s[j:]
ANCH = '/* ===== end task CX-U2 ===== */\n'
assert s.count(ANCH) == 1, 'anchor'
s = s.replace(ANCH, ANCH + BLK)
open(IDX, 'w', encoding='utf-8').write(s)
print('task RV-U1 block inserted')
