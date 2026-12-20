#!/usr/bin/env python3
"""Task PWA (21 Dec 2026): no render ahead and no woken web engine while 421Thalamus plays; the loudness map waits 2 s after Stop.
Idempotent: python3 tools/edits/pwa/pwa_edit.py [index.html]. Inserts pwa_block.js right after task HVO's web engine block (wrappers only)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'pwa_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ---- task PWA (', '/* ---- end task PWA ---- */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ---- end task HVO (web engine) ---- */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task PWA applied')
