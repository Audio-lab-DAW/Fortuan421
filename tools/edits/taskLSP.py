#!/usr/bin/env python3
"""Task LSP (Ilja, 6 Dec 2026): the chosen glass buttons in devices: a fainter, wider glow, five moving patterns, and a faint light spill.
Run from the repository root: python3 tools/edits/taskLSP.py   (asserts a unique anchor; re-run on a fresh index.html after a rebase)"""
import io, os, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task LSP' in s: sys.exit('already applied')
blk = io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskLSP_block.js'), encoding='utf-8').read()
A = "/* live fix (6 Dec): the scale ticks on faders (span.scS inside .tvt / .fd)"
assert s.count(A) == 1, s.count(A)
assert '(function lfDevGlow(){' in s and s.index('(function lfDevGlow(){') < s.index(A)
assert '@keyframes lfGlassSmoke{' in s
for nm in ('lspGlow', 'lspSwirl', 'lspSweep', 'lspTide', 'lspEight'):
    assert nm not in s, nm
s = s.replace(A, blk + A)
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
