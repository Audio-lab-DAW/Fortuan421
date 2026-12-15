#!/usr/bin/env python3
"""Task XLT (15 Dec 2026): Extra light mode. Idempotent: python3 tools/edits/xlt/xlt_edit.py [index.html]
Inserts xlt_block.js right after task MXO (same block, so it can wrap MXO's helpers)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'xlt_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task XLT (', '/* ===== end of task XLT ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MXO ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task XLT applied')
