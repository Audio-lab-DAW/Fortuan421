#!/usr/bin/env python3
"""Task BAK (15 Dec 2026): bake static drawing. Idempotent: python3 tools/edits/bak/bak_edit.py [index.html]
Inserts bak_block.js right after task MXF (same main-script block)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'bak_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task BAK (', '/* ===== end of task BAK ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MXF ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task BAK applied')
