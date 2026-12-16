#!/usr/bin/env python3
"""Task MSS (16 Dec 2026): the Master strip's stereoscope is a copy of the bottom-left (Map strip) one. Idempotent: python3 tools/edits/mss/mss_edit.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'mss_block.js'), encoding='utf-8').read()
M, E = '/* ===== task MSS (', '/* ===== end of task MSS ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MPD ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task MSS applied')
