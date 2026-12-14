#!/usr/bin/env python3
"""Task ATB: the assistant's transitions kit, bass locked to the kick, variation maker and shared spaces (skills in task APX's registry).
Idempotent (the block is refreshed on a re-run): python3 tools/edits/atb/atb_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'atb_block.js'), encoding='utf8').read()
H = '/* ===== task ATB (Ilja'
E = '/* ===== end task ATB ===== */\n'
if H in s:
    i = s.index(H); j = s.index(E, i) + len(E)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== end task ASG ===== */\n'
    if s.count(a) != 1:
        a = '/* ===== end task ASG ===== */\n'
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
open(P, 'w', encoding='utf8').write(s)
print('ok')
