#!/usr/bin/env python3
"""Task CXL: Cortex layout, one-place microphone, touchable picture. Idempotent: python3 tools/edits/cxl/apply.py [index.html]"""
import sys, os
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if 'task CXL (Ilja' in s: print('CXL already applied'); sys.exit(0)
a = "/* ===== end task CX-U2 ===== */"
assert s.count(a) == 1, 'anchor'
s = s.replace(a, a + "\n" + open(os.path.join(H, 'cxl_block.js'), encoding='utf-8').read().rstrip('\n'))
# the dial screens: Morph stays the main dial; Sensitivity is no longer on the first page, Mix keeps its screen
open(F, 'w', encoding='utf-8').write(s); print('CXL applied')
