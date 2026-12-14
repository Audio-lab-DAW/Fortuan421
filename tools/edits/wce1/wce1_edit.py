#!/usr/bin/env python3
"""Task WCE 1 (14 Dec 2026): window tab engine stage 1, the Mixer (notch tab NAME · pin · X, name menu on right-click).
Idempotent: python3 tools/edits/wce1/wce1_edit.py [index.html]. Run on a clean index.html of main."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
B = open(os.path.join(H, 'wce1_block.js'), encoding='utf-8').read()
M, E = '/* ===== task WCE 1 (14 Dec 2026)', '/* ===== end of task WCE 1 ===== */\n'
if M in s:  # WCE 1c and later: replace the block in place
    a = s.index(M); b = s.index(E, a) + len(E)
    s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task MGW ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
# WCE 1f: light-engine hook room.ext (lamps of nearby containers outside the room also light it)
HA = "if(room.skip)els=[...els].filter(e=>!e.closest(room.skip));"
HK = "/* task WCE 1f hook (Ilja 14 Dec 23:40): room.ext names containers outside this room whose lamps also light it (the Mixer tab catches the strips' light); only lamps within reach count, measured only when this room is relit */if(room.ext){const f0=fx.getBoundingClientRect(),xs=[];for(const c of document.querySelectorAll(room.ext))for(const e of c.querySelectorAll(GEN+','+FRAME)){if(room.skip&&e.closest(room.skip))continue;const r=e.getBoundingClientRect();if(r.width&&Math.max(f0.left-r.right,r.left-f0.right,f0.top-r.bottom,r.top-f0.bottom)<REACH)xs.push(e)}if(xs.length)els=[...els,...xs]}"
if HK not in s:
    assert s.count(HA) == 1, 'hook anchor'
    s = s.replace(HA, HA + HK)
CA = "for(let p=el.parentElement;p&&p!==root;p=p.parentElement){let q=cache.get(p);"
CB = "for(let p=el.parentElement;p&&p!==root&&p!==document.body/* task WCE 1f: a lamp from outside the room (room.ext) walks up to the body, whose overflow is the viewport's, not a clip */;p=p.parentElement){let q=cache.get(p);"
if CB not in s:
    assert s.count(CA) == 1, 'clip anchor'
    s = s.replace(CA, CB)
open(P, 'w', encoding='utf-8').write(s)
print('task WCE 1 applied')
