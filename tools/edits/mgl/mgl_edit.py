#!/usr/bin/env python3
"""Task MGL (14 Dec 2026, benchmark B1 fixes #3/#4/#13): fewer canvases drawn per frame, so the graphics process does less.
Idempotent: python3 tools/edits/mgl/mgl_edit.py [index.html]"""
import sys, os
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
def rep(a, b, n=1):
    global s
    if b in s: return
    assert s.count(a) == n, (a[:80], s.count(a)); s = s.replace(a, b)
# 1. the stereoscope engine's per-track pictures live in one shared canvas (an atlas): one canvas job per frame instead of one per track
rep('c.drawImage(E.cv,0,0,SSE.W,SSE.H,x,y,w,h);SSE.n.copy++;', 'c.drawImage(E.cv,E.ox|0,E.oy|0,SSE.W,SSE.H,x,y,w,h);SSE.n.copy++;')
rep("c.drawImage(E.cv,0,0,SSE.W,SSE.H,0,0,W,H);c.globalCompositeOperation='source-over';SSE.n.copy++}", "c.drawImage(E.cv,E.ox|0,E.oy|0,SSE.W,SSE.H,0,0,W,H);c.globalCompositeOperation='source-over';SSE.n.copy++}")
# 2. automation playback repainted every control of the page (paintAll(document)) whenever one automated value moved: now only the controls whose value changed
rep('e.set(e.spec.v(n));PALAST.set(e.id,n);touched=true}\n  if(touched){paintAll(document);changed(false)}}', 'e.set(e.spec.v(n));PALAST.set(e.id,n);touched=true}\n  if(touched){mglPaintAuto();changed(false)}}')
BLOCK = open(os.path.join(os.path.dirname(__file__), 'mgl_block.js'), encoding='utf-8').read().strip()
A = '/* ===== end of task SSE ===== */\n'
if '/* ===== task MGL ' not in s:
    assert s.count(A) == 1; s = s.replace(A, A + BLOCK + '\n')
else:
    i = s.index('/* ===== task MGL '); j = s.index('/* ===== end of task MGL ===== */', i) + len('/* ===== end of task MGL ===== */')
    s = s[:i] + BLOCK + s[j:]
open(P, 'w', encoding='utf-8').write(s)
print('task MGL edits applied')
