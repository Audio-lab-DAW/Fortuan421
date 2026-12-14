#!/usr/bin/env python3
"""Task MXZ (15 Dec 2026): Mixer channel/master layout fixes. Idempotent: python3 tools/edits/mxz/mxz_edit.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'mxz_block.js'), encoding='utf-8').read()
M, E = '/* ===== task MXZ (', '/* ===== end of task MXZ ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task WCE 1 ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task MXZ applied')
