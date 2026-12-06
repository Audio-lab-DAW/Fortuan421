#!/usr/bin/env python3
"""task BH4 P2: Black Hole's panel (p2_block.js) right after the P1 block. Re-runnable: re-puts P1 (p1.py) and replaces an
existing P2 block. Bumps VERSION when given one.   python3 tools/feature-lab/bh4/p2.py [index.html] [version]"""
import sys, os, re, subprocess
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
subprocess.check_call([sys.executable, os.path.join(HERE, 'p1.py'), F])
s = open(F, encoding='utf-8').read()
blk = open(os.path.join(HERE, 'p2_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
A0, A1 = "/* ===== task BH4 P2:", "/* ===== end task BH4 P2 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* ===== end task BH4 P1 ===== */\n"
assert s.count(anchor) == 1, 'anchor: the end of the P1 block'
assert 'function bhArrange' not in s, 'no other Black Hole panel'
s = s.replace(anchor, anchor + blk)
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('BH4 P2 in', F, 'version', VER or '(unchanged)')
