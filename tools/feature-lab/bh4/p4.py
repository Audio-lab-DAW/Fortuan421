#!/usr/bin/env python3
"""task BH4 P4: BH3's drawing (tools/bh-lab/bh-display.js, pasted as it is) and bhp4Draw (p4_block.js) right after the P3 block.
Re-runnable: replaces an existing P4 block; puts P3 (p3.py) only when missing. Bumps VERSION when given one.
   python3 tools/feature-lab/bh4/p4.py [index.html] [version]"""
import sys, os, re, subprocess
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
s = open(F, encoding='utf-8').read()
if '/* ===== end task BH4 P3 ===== */' not in s:
    subprocess.check_call([sys.executable, os.path.join(HERE, 'p3.py'), F]); s = open(F, encoding='utf-8').read()
dis = open(os.path.join(ROOT, 'tools', 'bh-lab', 'bh-display.js'), encoding='utf-8').read().rstrip('\n')
assert dis.count('const bhDisplay=') == 1 and '</script' not in dis, 'the drop-in: one bhDisplay, no script end'
blk = open(os.path.join(HERE, 'p4_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
blk = blk.replace('@@BHDISPLAY@@', dis)
A0, A1 = "/* ===== task BH4 P4:", "/* ===== end task BH4 P4 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* ===== end task BH4 P3 ===== */\n"
assert s.count(anchor) == 1, 'anchor: the end of the P3 block'
assert 'const bhDisplay=' not in s and 'function bhp4Draw' not in s and 'function bhp3Draw' in s, 'anchors: P3 there, no other P4'
s = s.replace(anchor, anchor + blk)
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('BH4 P4 in', F, 'version', VER or '(unchanged)')
