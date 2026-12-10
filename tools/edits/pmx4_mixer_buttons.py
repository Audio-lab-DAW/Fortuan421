#!/usr/bin/env python3
"""task PMX4 (Ilja, 10 Dec 19:43): Volume opens/closes the Mixer, Pan & Send cycles pan and sends while it is open.
Inserts tools/edits/pmx4_block.js before the end of task PMX. Re-runnable: python3 tools/edits/pmx4_mixer_buttons.py index.html"""
import sys, os
p = sys.argv[1]; s = open(p).read()
blk = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pmx4_block.js')).read()
A = '/* task PMX4 (Ilja, 10 Dec 19:43'; E = '/* ===== end of task PMX ===== */'
if A in s:
    i = s.index(A); j = s.index(E, i); s = s[:i] + blk + s[j:]
else:
    assert s.count(E) == 1; s = s.replace(E, blk + E)
open(p, 'w').write(s); print('ok')
