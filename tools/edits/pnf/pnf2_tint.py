#!/usr/bin/env python3
# task PNF 2 (Ilja's picks, 13 Dec 2026 08:14Z): Tint notes, quiet dot, automatic grid, selection light as edge highlights without glow.
# Inserts tools/edits/pnf/pnf2_block.js before the PRV block and hooks it into drawPR, prvNote, prvLitPrep, prvLitNote, dsP1Out, dsP1Root, dsP2Name.
import os
d=os.path.dirname(os.path.abspath(__file__));p=os.path.join(d,'..','..','..','index.html');s=open(p,encoding='utf-8').read()
if 'task PNF 2' in s: print('already applied');raise SystemExit
blk=open(os.path.join(d,'pnf2_block.js'),encoding='utf-8').read()
R=[
("/* ===== task PRV: velocity views and the wave ghost ===== */", blk+"/* ===== task PRV: velocity views and the wave ghost ===== */"),
("if(n.m){g.strokeStyle=t.color;g.globalAlpha=.6;g.lineWidth=1;g.setLineDash([3,2]);","if(n.m&&pnfOn())pnfMuted(g,x,y,nw);else if(n.m){g.strokeStyle=t.color;g.globalAlpha=.6;g.lineWidth=1;g.setLineDash([3,2]);"),
("if(n.sel){if(PRVL.r)prvGlowNote(g,x,y,nw);","if(n.sel){if(pnfOn())pnfSel(g,n,x,y,nw);else if(PRVL.r)prvGlowNote(g,x,y,nw);"),
("{g.fillStyle=n.m?t.color:'#0b0b0e';g.fillText(nname(n.p),x+4,y+PR.rh/2+3.5)}","{g.fillStyle=pnfOn()?pnfTxt(n):n.m?t.color:'#0b0b0e';g.fillText(nname(n.p),x+(pnfOn()?7:4),y+PR.rh/2+3.5)}"),
("g.fillStyle=n.m?col:'rgba(0,0,0,.72)';g.fillText(dsNN(n.p),x+4,","g.fillStyle=pnfOn()?pnfTxt(n):n.m?col:'rgba(0,0,0,.72)';g.fillText(dsNN(n.p),x+(pnfOn()?7:4),"),
("if(m==='heat')col=prvHeat(n.v);\n  if(dq){","if(m==='heat')col=prvHeat(n.v);\n  if(pnfOn())pnfNote(g,n,x,y,nw,col);else if(dq){"),
("PRVL.r=R;\n  /* task PRV 6","PRVL.r=R;if(pnfOn())return;/* task PNF 2: no halo */\n  /* task PRV 6"),
("function prvLitNote(g,x,y,nw){const D=40;","function prvLitNote(g,x,y,nw){if(pnfOn())return pnfLit(g,x,y,nw);const D=40;"),
("function dsP1Out(g,DQ,n,x,y,nw){if(!DQ.sc||DQ.drum||dsP1In(DQ.sc,n.p))return;","function dsP1Out(g,DQ,n,x,y,nw){if(!DQ.sc||DQ.drum||dsP1In(DQ.sc,n.p))return;if(pnfOn()){pnfDot(g,n,x,y,nw);return}"),
("function dsP1Root(g,DQ,y,w){if(!DQ.on||!DQ.sc)return;","function dsP1Root(g,DQ,y,w){if(pnfOn()||!DQ.on||!DQ.sc)return;"),
("col=dsP1Row(DQ,deg,col);","col=pnfOn()?pnfRow(DQ,deg,blk,sc):dsP1Row(DQ,deg,col);"),
("const b0=PR.x,b1=PR.x+(w-KEYW)/PR.ppb;const LKP=lkPR();","pnfBands(g,DQ,w,gh);const b0=PR.x,b1=PR.x+(w-KEYW)/PR.ppb;const LKP=lkPR();"),
]
for a,b in R:
    assert s.count(a)==1,(s.count(a),a[:60])
    s=s.replace(a,b)
open(p,'w',encoding='utf-8').write(s);print('ok')
