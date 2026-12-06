#!/usr/bin/env python3
"""task AS4 C2: puts Proxima Centauri's plain panel (c2_block.js) into index.html right after the 'task AS4 C1' block (run c1.py
first). Re-runnable: an existing 'task AS4 C2' block is replaced. Bumps VERSION when given one.
   python3 tools/feature-lab/as4/c2.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
blk = open(os.path.join(HERE, 'c2_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
A0, A1 = "/* ===== task AS4 C2:", "/* ===== end task AS4 C2 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* ===== end task AS4 C1 ===== */\n"
assert s.count(anchor) == 1, 'anchor: the end of task AS4 C1'
k = s.index(anchor) + len(anchor)
s = s[:k] + blk + s[k:]
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('AS4 C2 in', F, 'version', VER or '(unchanged)')
