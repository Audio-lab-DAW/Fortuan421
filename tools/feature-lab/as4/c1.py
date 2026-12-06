#!/usr/bin/env python3
"""task AS4 C1: puts the Proxima Centauri block (c1_block.js) into index.html after Quasar's blocks (lane QS3) and before
task NB's analysis devices note (it reads NB's NBA_INST and NI_SMPI, Quasar's QS.tabs when there). Re-runnable: an existing 'task AS4 C1'
block is replaced. Bumps VERSION when given one.
   python3 tools/feature-lab/as4/c1.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
blk = open(os.path.join(HERE, 'c1_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
A0, A1 = "/* ===== task AS4 C1:", "/* ===== end task AS4 C1 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* task NB FX run 47: the analysis devices in 421Brain"
assert s.count(anchor) == 1, 'anchor: task NB FX run 47 note'
k = s.index(anchor)
assert s.find("const NI_SMPI=") != -1 and s.find("const NI_SMPI=") < k, 'NI_SMPI comes before the anchor'
assert s.find("const NBA_INST=") != -1 and s.find("const NBA_INST=") < k, 'NBA_INST comes before the anchor'
assert "PRESETS.acen" not in s, 'no other Proxima Centauri'
s = s[:k] + blk + s[k:]
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('AS4 C1 in', F, 'version', VER or '(unchanged)')
