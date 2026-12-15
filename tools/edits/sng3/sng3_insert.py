"""task SNG3: put the Sing-in-421Thalamus block (sng3_block.js) into index.html after the end of task NP 13 (after nbMonMode, nbFxP and NBMO; SNG2's functions are defined earlier).
Re-running replaces the block. Run sng1_insert.py and sng2_insert.py first.
  python3 tools/edits/sng3/sng3_insert.py [index.html]"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
BLK = open(os.path.join(HERE, 'sng3_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = open(IDX, encoding='utf-8').read()
assert '/* ===== end task SNG2 ===== */' in s, 'run sng2_insert.py first'
ANCH = '/* end of task NP 13 */\n'
assert s.count(ANCH) == 1, 'anchor'
A, Z = '/* ===== task SNG3 (', '/* ===== end task SNG3 ===== */\n'
if A in s:
    i = s.index(A); j = s.index(Z, i) + len(Z); s = s[:i] + s[j:]
s = s.replace(ANCH, ANCH + BLK)
open(IDX, 'w', encoding='utf-8').write(s)
print('task SNG3 block inserted')
