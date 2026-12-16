#!/usr/bin/env python3
"""Task MPD (16 Dec 2026): Master picture on its own canvas, pan screen frame when silent. Idempotent: python3 tools/edits/mpd/mpd_edit.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'mpd_block.js'), encoding='utf-8').read()
M, E = '/* ===== task MPD (', '/* ===== end of task MPD ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task SSV ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task MPD applied')
