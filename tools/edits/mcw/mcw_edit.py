#!/usr/bin/env python3
"""Task MCW (16 Dec 2026): per-channel Mixer width drag. Idempotent: python3 tools/edits/mcw/mcw_edit.py [index.html]
Inserts mcw_block.js right after task NLC (top level of the main script)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'mcw_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task MCW (', '/* ===== end of task MCW ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task NLC ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task MCW applied')
