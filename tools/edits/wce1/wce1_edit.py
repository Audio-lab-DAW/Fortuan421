#!/usr/bin/env python3
"""Task WCE 1 (14 Dec 2026): window tab engine stage 1, the Mixer (notch tab NAME · pin · X, name menu on right-click).
Idempotent: python3 tools/edits/wce1/wce1_edit.py [index.html]. Run on a clean index.html of main."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'wce1_block.js'), encoding='utf-8').read()
if '/* ===== task WCE 1 (14 Dec 2026)' not in s:
    A = '/* ===== end of task MGW ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task WCE 1 applied')
