#!/usr/bin/env python3
"""Task MXF (15 Dec 2026): sleeping Mixer strips skipped by the app's drawing, light engine one-room relight fix, no second
relight pass for automated faders. Idempotent: python3 tools/edits/mxf/mxf_edit.py [index.html]
Inserts mxf_block.js right after task MXO's block (same block scope: it uses MXO, mxoOn) and fixes LSP_HOOKS.touch in index.html."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'mxf_block.js'), encoding='utf-8').read()
REP = [
 ("touch(el){/* task OMT: a lamp of one room relights that room only */if(el&&el.nodeType===1&&UI.omtLsp!==false){",
  "touch(el){/* task OMT: a lamp of one room relights that room only */if(el&&el.nodeType===1&&window.LSP_TOUCH_OLD===true)return;/* task MXF: UI is not reachable in here; the old test threw, so nothing was relit */if(el&&el.nodeType===1&&window.LSP_TOUCH_ALL!==true){"),
]
s = open(P, encoding='utf-8').read()
for a, b in REP:
    if b in s: continue
    assert s.count(a) == 1, a[:60]
    s = s.replace(a, b)
M, E = '/* ===== task MXF (', '/* ===== end of task MXF ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MXO ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
print('task MXF applied')
