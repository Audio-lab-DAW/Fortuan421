#!/usr/bin/env python3
"""Task BMA2 (14 Dec 2026): Lightest leftovers on slow machines (renders wait while frames are late, stereoscope tweens and peak-mark colour 30/s).
Idempotent: python3 tools/edits/bma2/bma2_edit.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'bma2_block.js'), encoding='utf-8').read()
if '/* ===== task BMA2 (14 Dec 2026' not in s:
    A = '/* ===== end of task BMA ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task BMA2 applied')
