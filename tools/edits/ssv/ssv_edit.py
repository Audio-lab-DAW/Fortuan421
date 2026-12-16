#!/usr/bin/env python3
"""Task SSV (16 Dec 2026): Mixer stereoscopes on every strip (Optimised/Full), screen lines on first open, no dotted rows,
20 % smaller Mixer tab with a taller master. Idempotent: python3 tools/edits/ssv/ssv_edit.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'ssv_block.js'), encoding='utf-8').read()
M, E = '/* ===== task SSV (', '/* ===== end of task SSV ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task XLT ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task SSV applied')
