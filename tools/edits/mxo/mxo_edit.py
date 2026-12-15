#!/usr/bin/env python3
"""Task MXO (15 Dec 2026): Mixer speed-ups. Idempotent: python3 tools/edits/mxo/mxo_edit.py [index.html]
Inserts mxo_block.js after task ISL and adds two small light-engine hooks (room.cull, LSP_HOOKS.roomOf) to index.html
and to tools/edits/taskLSP8_block.js (the light engine's source), so a later taskLSP_sync keeps them."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
LSPB = os.path.join(H, '..', 'taskLSP8_block.js')
B = open(os.path.join(H, 'mxo_block.js'), encoding='utf-8').read()
REP = [
 ("if(room.skip)els=[...els].filter(e=>!e.closest(room.skip));",
  "if(room.skip)els=[...els].filter(e=>!e.closest(room.skip));if(room.cull)els=[...els].filter(e=>!e.closest(room.cull));/* task MXO: sleeping (off-screen) Mixer strips */"),
 ("const flats=fx.matches(FLAT)?[fx]:(room.own?[fx]:[]).concat([...fx.querySelectorAll(FLAT)]);",
  "let flats=fx.matches(FLAT)?[fx]:(room.own?[fx]:[]).concat([...fx.querySelectorAll(FLAT)]);if(room.cull)flats=flats.filter(e=>e===fx||!e.closest(room.cull));"),
 ("for(const el of fx.querySelectorAll(RCV)){if(el.closest('.lspL'))continue;",
  "for(const el of fx.querySelectorAll(RCV)){if(el.closest('.lspL')||(room.cull&&el.closest(room.cull)))continue;"),
 ("for(const cv of fx.querySelectorAll('canvas')){const r=cv.getBoundingClientRect();",
  "for(const cv of fx.querySelectorAll('canvas')){if(room.cull&&cv.closest(room.cull))continue;const r=cv.getBoundingClientRect();"),
 (" function lspRO(ents){for(const q of ROOMS)q.flatDirty=true;lspSoon();",
  " function lspRO(ents){const mxoR=window.MXO_HOOKS&&MXO_HOOKS.roMix&&MXO_HOOKS.roMix(ents,ROOMS);/* task MXO: the Mixer window (it floats) resized: only its own rooms are relit */if(mxoR){for(const q of mxoR){q.flatDirty=true;lspSoon(q)}}else{for(const q of ROOMS)q.flatDirty=true;lspSoon()}"),
 ("for(const m of fx.querySelectorAll('.mxi')){const R=m.getBoundingClientRect();",
  "if(window.MXO_HOOKS&&MXO_HOOKS.scrSame&&MXO_HOOKS.scrSame(r,fx,w))return;/* task MXO: effect lists unchanged */for(const m of fx.querySelectorAll('.mxi')){if(r.cull&&m.closest(r.cull))continue;const R=m.getBoundingClientRect();"),
 ("room(o){/* task P1P: a room of another lane (a window of its own) */",
  "roomOf(sel){/* task MXO: a room's settings object (cull) */return ROOMS.find(r=>r.sel===sel)||null},room(o){/* task P1P: a room of another lane (a window of its own) */"),
]
def patch(s, name):
    for a, b in REP:
        if b in s: continue
        assert s.count(a) == 1, (name, a[:60])
        s = s.replace(a, b)
    return s
s = patch(open(P, encoding='utf-8').read(), 'index')
M, E = '/* ===== task MXO (', '/* ===== end of task MXO ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end task ISL ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
open(P, 'w', encoding='utf-8').write(s)
if os.path.exists(LSPB):
    t = open(LSPB, encoding='utf-8').read(); t2 = patch(t, 'lspblock')
    if t2 != t: open(LSPB, 'w', encoding='utf-8').write(t2)
print('task MXO applied')
