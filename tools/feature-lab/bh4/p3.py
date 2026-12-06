#!/usr/bin/env python3
"""task BH4 P3: Black Hole's first display (p3_block.js) right after the P2 block. Re-runnable: puts P1 and P2 (p2.py) only when missing (other lanes now read FXDEF.bhole) and
replaces an existing P3 block. Bumps VERSION when given one.   python3 tools/feature-lab/bh4/p3.py [index.html] [version]"""
import sys, os, re, subprocess
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '/* ===== end task BH4 P2 ===== */' not in s:
    subprocess.check_call([sys.executable, os.path.join(HERE, 'p2.py'), F]); s = open(F, encoding='utf-8').read()
blk = open(os.path.join(HERE, 'p3_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
A0, A1 = "/* ===== task BH4 P3:", "/* ===== end task BH4 P3 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* ===== end task BH4 P2 ===== */\n"
assert s.count(anchor) == 1, 'anchor: the end of the P2 block'
assert 'function bhp3Draw' not in s and 'function nbMIn(' in s and 'const PX_HOOKS=' in s, 'anchors: nbMIn, PX_HOOKS, no other P3'
s = s.replace(anchor, anchor + blk)
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('BH4 P3 in', F, 'version', VER or '(unchanged)')
