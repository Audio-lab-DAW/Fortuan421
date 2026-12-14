#!/usr/bin/env python3
"""Task ARF: the assistant learns reference track match, the energy map and the fix-it list (three skills in the shared registry AIS,
one tick-off engine where every item is one undo step). Idempotent (a re-run refreshes the block):
python3 tools/edits/arf/arf_edit.py   Anchor: after the last assistant block that is in (AMK, else AXR, AXS, AXC, ASG, APX). Wrappers only."""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'arf_block.js'), encoding='utf8').read()
if '/* ===== task ARF (Ilja' in s:
    i = s.index('/* ===== task ARF (Ilja'); e = '/* ===== end task ARF ===== */\n'; j = s.index(e, i) + len(e)
    s = s[:i] + block + s[j:]
else:
    for t in ('AMK', 'AXR', 'AXS', 'AXC', 'ASG', 'APX'):
        a = '/* ===== end task %s ===== */\n' % t
        if a in s: break
    else: sys.exit('no assistant block found')
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
open(P, 'w', encoding='utf8').write(s)
print('ok')
