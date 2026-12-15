"""task SNG2: put the Sing device block (sng2_block.js) into index.html after the end of task CX-U2 (after ND, the device kit and SNG1).
Re-running replaces the block. Run tools/edits/sng1/sng1_insert.py first.
  python3 tools/edits/sng2/sng2_insert.py [index.html]"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
BLK = open(os.path.join(HERE, 'sng2_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = open(IDX, encoding='utf-8').read()
assert '/* ===== task SNG1 (' in s, 'run sng1_insert.py first'
A, Z = '/* ===== task SNG2 (', '/* ===== end task SNG2 ===== */\n'
if A in s:
    i = s.index(A); j = s.index(Z, i) + len(Z); s = s[:i] + s[j:]
ANCH = '/* ===== end task CX-U2 ===== */\n'
assert s.count(ANCH) == 1, 'anchor'
s = s.replace(ANCH, ANCH + BLK)
open(IDX, 'w', encoding='utf-8').write(s)
print('task SNG2 block inserted')
