"""task SNG5: put the Sing harmony block (sng5_block.js) into index.html right after the end of task SNG4. Re-running replaces the block.
  python3 tools/edits/sng5/sng5_insert.py [index.html]"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
BLK = open(os.path.join(HERE, 'sng5_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = open(IDX, encoding='utf-8').read()
A, Z = '/* ===== task SNG5 (', '/* ===== end task SNG5 ===== */\n'
if A in s:
    i = s.index(A); j = s.index(Z, i) + len(Z); s = s[:i] + s[j:]
ANCH = '/* ===== end task SNG4 ===== */\n'
assert s.count(ANCH) == 1, 'run sng4_insert.py first'
s = s.replace(ANCH, ANCH + BLK)
open(IDX, 'w', encoding='utf-8').write(s)
print('task SNG5 block inserted')
