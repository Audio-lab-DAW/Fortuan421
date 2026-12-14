#!/usr/bin/env python3
"""Task AMK: six measured mixing checks for the assistant (phase, mono, vocal chain, width, rides, export check), in task APX's AIS registry.
Idempotent (the block is refreshed on a re-run): python3 tools/edits/amk/amk_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'amk_block.js'), encoding='utf8').read()
H = '/* ===== task AMK (Ilja'
E = '/* ===== end task AMK ===== */\n'
if H in s:
    i = s.index(H); j = s.index(E, i) + len(E)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== end task AXR ===== */\n'
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
open(P, 'w', encoding='utf8').write(s)
print('ok')
