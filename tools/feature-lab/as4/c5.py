#!/usr/bin/env python3
"""task AS4 C5: the cockpit follows automation, modulators and macros (paEnum's set marks the id; the next cockpit frame takes it in).
Goes right after the 'task AS4 C4' block (run c4.py first). Re-runnable: an existing 'task AS4 C5' block is replaced. Bumps VERSION when
given one.
   python3 tools/feature-lab/as4/c5.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
body = open(os.path.join(HERE, 'c5_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
A0, A1 = "/* ===== task AS4 C5:", "/* ===== end task AS4 C5 ===== */\n"
head = "/* ===== task AS4 C5: Proxima Centauri's cockpit follows automation, modulators and macros. ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* ===== end task AS4 C4 ===== */\n"
assert s.count(anchor) == 1, 'anchor: the end of task AS4 C4'
k = s.index(anchor) + len(anchor)
s = s[:k] + head + body + A1 + s[k:]
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('AS4 C5 in', F, 'version', VER or '(unchanged)')
