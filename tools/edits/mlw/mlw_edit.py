#!/usr/bin/env python3
"""Task MLW (Ilja 16 Dec 2026): sunk-in fader wells in Level meters view; Mixer strips and pictures ready before they scroll in.
   python3 tools/edits/mlw/mlw_edit.py [index.html]   (idempotent; block goes after task MPF)"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'mlw_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task MLW (', '/* ===== end of task MLW ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MPF ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
O = "const off=x1<L-pw||x0>R+pw;"
N = "const mg=typeof mlwMg==='function'?mlwMg(pw,R-L):pw/* task MLW: wake further ahead */,off=x1<L-mg||x0>R+mg;"
if N not in s:
    assert s.count(O) == 1, 'mxoCull anchor'
    s = s.replace(O, N)
open(P, 'w', encoding='utf-8').write(s)
print('task MLW applied')
