#!/usr/bin/env python3
"""Task MCF (16 Dec 2026): Mixer channel contents fit a thin or wide channel. Idempotent: python3 tools/edits/mcf/mcf_edit.py [index.html]
Inserts mcf_block.js right after task MCW, and lets msqFit (task MSQ) measure the picture size on a normal-width channel (mcfRef)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'mcf_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task MCF (', '/* ===== end of task MCF ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MCW ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
O = "function msqFit(w){const ms=w.querySelector('.mxs');if(!ms||w.classList.contains('mxnov'))return;const pr=ms.querySelector('.mx[data-id]:not(.master)'),"
N = "function msqFit(w){const ms=w.querySelector('.mxs');if(!ms||w.classList.contains('mxnov'))return;const pr=(typeof mcfRef==='function'&&mcfRef(ms))/* task MCF */||ms.querySelector('.mx[data-id]:not(.master)'),"
if N not in s:
    assert s.count(O) == 1, 'msqFit anchor'
    s = s.replace(O, N)
R = [("const by0=sy0+S0+10;if(mxOpt('stereo','phase')&&H-by0>24){",
      "const by0=sy0+S0+10,mcfH=typeof mcfSnap==='function'?mcfSnap(H-sy0,S0)+sy0:H/* task MCF: whole rows only */;g.save();g.beginPath();g.rect(0,0,W,mcfH);g.clip();if(mxOpt('stereo','phase')&&mcfH-by0>=18){"),
     ("else{const S0=Math.min(W,H)/* task MSQ 3: always the whole square */,", "else{const S0=typeof mcfSq==='function'?mcfSq(W,H):Math.min(W,H)/* task MSQ 3: always the whole square; task MCF: bigger in a wide channel */,"),
     ("g.globalAlpha=1}}}\n    if(isM&&!cv.dataset.hk)", "g.globalAlpha=1}}g.restore()}\n    if(isM&&!cv.dataset.hk)"),
     ("MXC.g.clearRect(0,0,MXC.cv.width,MXC.cv.height);MXC.force=2;try{dirty=true}catch(e){}},{passive:true})",
      "if(!(typeof mcfScroll==='function'&&mcfScroll(ms)))MXC.g.clearRect(0,0,MXC.cv.width,MXC.cv.height);/* task MCF: slide, no wipe */MXC.force=2;try{dirty=true}catch(e){}},{passive:true})")]
for o, n in R:
    if n not in s:
        assert s.count(o) == 1, ('anchor', o[:40])
        s = s.replace(o, n)
open(P, 'w', encoding='utf-8').write(s)
print('task MCF applied')
