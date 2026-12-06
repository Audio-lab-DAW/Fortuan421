#!/usr/bin/env python3
"""task QS3 Q3: Quasar's display (q3_block.js) right after the Q2 block. Re-runnable: re-puts Q1 and Q2 (q2.py) and replaces an
existing Q3 block. Bumps VERSION when given one.   python3 tools/feature-lab/qs3/q3.py [index.html] [version]"""
import sys, os, re, subprocess
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
A0, A1 = "/* ===== task QS3 Q3:", "/* ===== end task QS3 Q3 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
    open(F, 'w', encoding='utf-8').write(s)
subprocess.check_call([sys.executable, os.path.join(HERE, 'q2.py'), F])
s = open(F, encoding='utf-8').read()
blk = open(os.path.join(HERE, 'q3_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
anchor = "/* ===== end task QS3 Q2 ===== */\n"
assert s.count(anchor) == 1, 'anchor: the end of the Q2 block'
assert 'function qsvTick' not in s, 'no other Quasar display'
for need in ('function bhp3Cols', 'function nbMIn', 'function drawIV', 'function renderFx', 'function fitRect', 'const PX_HOOKS'):
    assert need in s, need
assert s.find('function bhp3Cols') < s.index(anchor), "BH4's display block (bhp3Cols) comes before"
s = s.replace(anchor, anchor + blk)
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('QS3 Q3 in', F, 'version', VER or '(unchanged)')
