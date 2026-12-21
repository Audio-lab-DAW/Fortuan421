#!/usr/bin/env python3
"""Task PFZ (20 Dec 2026): minimised = no page frames, behind = even steps.
Idempotent: python3 tools/edits/pfz/pfz_edit.py [index.html]. Puts pfz_block.js at the end of the main block (last, so its wrappers are outermost)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'pfz_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task PFZ (', '/* ===== end of task PFZ ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end task CPP ===== */\n}\n'  # the closing brace of the main block: the block's own functions (aoFront, mxFit, pr3DynGate) are only reachable inside it
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A[:-2] + B + '}\n')
open(P, 'w', encoding='utf-8').write(s)
print('task PFZ applied')
