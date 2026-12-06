#!/usr/bin/env python3
"""task QS3 Q2: Quasar's panel (q2_block.js) right after the Q1 block. Re-runnable: re-puts Q1 (q1.py) and replaces an existing
Q2 block. Bumps VERSION when given one.   python3 tools/feature-lab/qs3/q2.py [index.html] [version]"""
import sys, os, re, subprocess
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
A0, A1 = "/* ===== task QS3 Q2:", "/* ===== end task QS3 Q2 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
    open(F, 'w', encoding='utf-8').write(s)
subprocess.check_call([sys.executable, os.path.join(HERE, 'q1.py'), F])
s = open(F, encoding='utf-8').read()
blk = open(os.path.join(HERE, 'q2_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
anchor = "/* ===== end task QS3 Q1 ===== */\n"
assert s.count(anchor) == 1, 'anchor: the end of the Q1 block'
assert 'function qsPanel' not in s, 'no other Quasar panel'
assert s.find('const BH4P=') != -1 and s.find('const BH4P=') < s.index(anchor), "BH4's panel block (BH4P) comes before"
s = s.replace(anchor, anchor + blk)
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('QS3 Q2 in', F, 'version', VER or '(unchanged)')
