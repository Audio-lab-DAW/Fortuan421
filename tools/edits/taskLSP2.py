#!/usr/bin/env python3
"""Task LSP 2 (Ilja, 6 Dec 2026): the light engine of the devices panel: LED-like fall of the glow, lit rims and cast shadows on what is near.
Run from the repository root: python3 tools/edits/taskLSP2.py   (asserts unique anchors; re-run on a fresh index.html after a rebase)"""
import io, os, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task LSP 2' in s: sys.exit('already applied')
blk = io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskLSP2_block.js'), encoding='utf-8').read()
# the button's own glow becomes a thin, more transparent core; the wide part is the engine's pool of light
OLD = "'{box-shadow:0 0 8px 0 '+mix(36)+',0 0 2px 0 '+mix(46)+',0 0 26px 5px '+mix(10)+',-12px 0 16px -3px '+mix(19)+',12px 0 16px -3px '+mix(19)+','+"
NEW = "'{box-shadow:0 0 2px 0 '+mix(40)+',0 0 5px 0 '+mix(16)+','+"
assert s.count(OLD) == 1, s.count(OLD)
A = "/* live fix (6 Dec): the scale ticks on faders (span.scS inside .tvt / .fd)"
assert s.count(A) == 1, s.count(A)
assert '(function lspGlow(){' in s and s.index('(function lspGlow(){') < s.index(A)
for nm in ('lspLight', 'lspMat', 'LSP_MAT', 'LSP_HOOKS', 'lspClip', 'lspGrad', 'lspRoom', 'lspPass', 'lspSoon', 'lspSun', 'lspStart'):
    assert nm not in s, nm
# the Settings mark (task SM, not this task's code; one factor added, nothing else changed): on a screen with fewer than 3 device pixels per
# unit its thin tilted rings looked jagged; the canvas is now drawn at twice that density and scaled down by the browser (smoother edges)
SM_OLD = "SM.px=Math.min(4,(window.devicePixelRatio||1)*sc);"
SM_NEW = "SM.px=Math.min(4,(window.devicePixelRatio||1)*sc);if(SM.px<3)SM.px=Math.min(4,SM.px*2)/* task LSP 2: drawn finer, scaled down */;"
assert s.count(SM_OLD) == 1, s.count(SM_OLD)
s = s.replace(OLD, NEW).replace(SM_OLD, SM_NEW).replace(A, blk + A)
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
