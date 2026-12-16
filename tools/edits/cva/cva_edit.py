#!/usr/bin/env python3
"""Task CVA (16 Dec 2026): adds made in the clip view stay in the clip view. Idempotent:
python3 tools/edits/cva/cva_edit.py [index.html] [version]
Inserts cva_block.js at the end of the app's main block (after task SXA); a later lane may append after it."""
import sys, os, re
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
V = sys.argv[2] if len(sys.argv) > 2 else None
B = open(os.path.join(H, 'cva_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task CVA (', '/* ===== end of task CVA ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task SXA */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
if V:
    s = re.sub(r"const VERSION='[\d.]+'", "const VERSION='%s'" % V, s, count=1)
open(P, 'w', encoding='utf-8').write(s)
print('task CVA applied')
