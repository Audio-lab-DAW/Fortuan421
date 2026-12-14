#!/usr/bin/env python3
"""Task AXR: report cards after every assistant action (mix check table, applied changes per track, writing results, compare
switches), an Amount slider 0-150 % with A/B on the newest edit, and next-step chips. Idempotent (a re-run refreshes the block):
python3 tools/edits/axr/axr_edit.py   Anchor: after task AXS if it is already in, else after task AXC."""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'axr_block.js'), encoding='utf8').read()
if '/* ===== task AXR (Ilja' in s:
    i = s.index('/* ===== task AXR (Ilja'); e = '/* ===== end task AXR ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== end task AXS ===== */\n' if '/* ===== end task AXS ===== */\n' in s else '/* ===== end task AXC ===== */\n'
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
open(P, 'w', encoding='utf8').write(s)
print('ok')
