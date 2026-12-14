#!/usr/bin/env python3
"""Task AXC: the assistant chat as a console (welcome with the song's status, solid command tabs, / palette, engineer persona).
Idempotent (the block is refreshed on a re-run): python3 tools/edits/axc/axc_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'axc_block.js'), encoding='utf8').read()
if '/* ===== task AXC (Ilja' in s:
    i = s.index('/* ===== task AXC (Ilja'); e = '/* ===== end task AXC ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== end task ASG ===== */\n'
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
open(P, 'w', encoding='utf8').write(s)
print('ok')
