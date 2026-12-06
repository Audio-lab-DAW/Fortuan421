#!/usr/bin/env python3
"""task BH4 P1: puts the Black Hole block (p1_block.js) into index.html after Echo Tape's style block (task NB H30 step 3),
never inside it. Re-runnable: an existing 'task BH4 P1' block is replaced. Bumps VERSION when given one.
   python3 tools/feature-lab/bh4/p1.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
blk = open(os.path.join(HERE, 'p1_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
A0, A1 = "/* ===== task BH4 P1:", "/* ===== end task BH4 P1 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "#fxin .etdev .etmore{height:22px;min-height:22px;padding:0 9px;font-size:11px;flex:none}`;document.head.append(st)}\n"
assert s.count(anchor) == 1, 'anchor: the end of Echo Tape style block'
assert s.count("ND('etape',") == 1 and "FXDEF.bhole" not in s.replace(blk, ''), 'Echo Tape is there, no other Black Hole'
s = s.replace(anchor, anchor + blk)
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('BH4 P1 in', F, 'version', VER or '(unchanged)')
