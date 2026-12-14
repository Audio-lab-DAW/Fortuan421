#!/usr/bin/env python3
"""Task OMT (14 Dec 2026): main-thread cost on the old Intel Mac (benchmark B1 1.455, brief OPUS 3) and the background rules there.
Idempotent: python3 tools/edits/omt/omt_edit.py [index.html]. Run on a clean index.html of main."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'omt_block.js'), encoding='utf-8').read()
if '/* ===== task OMT (14 Dec 2026' not in s:
    A = '/* ===== end of task BMA ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
R = [
 # 1. the Mixer button's red clip flash relit every room (all track headers too): now only the room the button is in
 ("touch(){lspSoon()},",
  "touch(el){/* task OMT: a lamp of one room relights that room only */if(el&&el.nodeType===1&&UI.omtLsp!==false){const r=ROOMS.find(q=>{const f=document.querySelector(q.sel);return !!f&&f.contains(el)});if(r){lspSoon(r);return}}lspSoon()},"),
 ("m.classList.remove('clfA','clfB');delete m.dataset.lspBoost;try{window.LSP_HOOKS&&LSP_HOOKS.touch()}catch(_){}",
  "m.classList.remove('clfA','clfB');delete m.dataset.lspBoost;try{window.LSP_HOOKS&&LSP_HOOKS.touch(m)}catch(_){}"),
 # 2. a fader cap moved by automation relit the whole Mixer room for every 0.3 % step: now from 1.5 % (and once at rest)
 ("if(m.attributeName==='style'?cap(m.target):(m.target.tagName==='BUTTON'",
  "if(m.attributeName==='style'?cap(m.target)&&!(typeof omtCapSkip==='function'&&omtCapSkip(m.target,r)):(m.target.tagName==='BUTTON'"),
]
for a, b in R:
    if b in s: continue
    assert s.count(a) == 1, 'anchor: ' + a[:60]
    s = s.replace(a, b)
a = "}})}try{window.LSP_HOOKS&&LSP_HOOKS.touch()}catch(_){}}\n/* right-click the Mixer button"
b = "}})}try{window.LSP_HOOKS&&LSP_HOOKS.touch(m)}catch(_){}}\n/* right-click the Mixer button"
if b not in s:
    assert s.count(a) == 1, 'clf2'
    s = s.replace(a, b)
open(P, 'w', encoding='utf-8').write(s)
print('task OMT applied')
