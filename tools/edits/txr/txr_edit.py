#!/usr/bin/env python3
"""Task TXR (16 Dec 2026): Mixer/device texture options behind LSP_HOOKS.mixGrain(n). Idempotent: python3 tools/edits/txr/txr_edit.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'txr_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task TXR (', '/* ===== end of task TXR ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task NLC ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task TXR applied')
