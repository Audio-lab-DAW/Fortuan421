#!/usr/bin/env python3
# task PNF 3 (Ilja, 13 Dec 2026 08:47Z): note light with less highlight, more reach and blocking by notes in the way.
import os
d=os.path.dirname(os.path.abspath(__file__));p=os.path.join(d,'..','..','..','index.html');s=open(p,encoding='utf-8').read()
if 'task PNF 3' in s: print('already applied');raise SystemExit
blk=open(os.path.join(d,'pnf3_block.js'),encoding='utf-8').read()
R=[("/* ===== end task PNF 2 ===== */\n","/* ===== end task PNF 2 ===== */\n"+blk),
("function pnfLit(g,x,y,nw){const D=Math.max(70,PR.rh*5)","function pnfLit(g,x,y,nw){if(UI.pnfL3!==false)return pnfLit3(g,x,y,nw);const D=Math.max(70,PR.rh*5)")]
for a,b in R:
    assert s.count(a)==1,(s.count(a),a[:60])
    s=s.replace(a,b)
open(p,'w',encoding='utf-8').write(s);print('ok')
