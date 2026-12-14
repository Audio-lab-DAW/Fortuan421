#!/usr/bin/env python3
"""Task ASG2: sidechain key for the Transient Shaper and the Resonance Suppressor (page side; 421Thalamus in native/engine).
Idempotent (the block is refreshed on a re-run): python3 tools/edits/asg/asg2_edit.py"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
P = os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf8').read()
block = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'asg2_block.js'), encoding='utf8').read()
H = '/* ===== task ASG2 (Ilja'
E = '/* ===== end task ASG2 ===== */\n'
if H in s:
    i = s.index(H); j = s.index(E, i) + len(E)
    s = s[:i] + block + s[j:]
else:
    a = '/* ===== end task ACM ===== */\n'
    if s.count(a) != 1: sys.exit('anchor not found once')
    j = s.index(a) + len(a)
    s = s[:j] + block + s[j:]
open(P, 'w', encoding='utf8').write(s)
print('ok')
