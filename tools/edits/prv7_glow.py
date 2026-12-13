#!/usr/bin/env python3
# task PRV 7 (Ilja, 13 Dec 07:13-07:14): selected notes have no outline any more, they glow (halo in the selection light, the
# note itself brighter), and the notes around them catch that light. With the light off (Lightest, Live, UI.prvLx=false) the old
# outline comes back so a selection is always visible. Clicking a velocity selects its note.
# (The note sound switch is built by the top bar thread: #prtSnd / UI.prtSnd.)
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:90],s.count(a))
    s=s.replace(a,b)
if 'task PRV 7' in s:
    print('already applied');raise SystemExit
rep("if(n.sel){rr(g,x,y+1,nw,PR.rh-2,2);g.strokeStyle='rgba(0,0,0,.6)';g.lineWidth=2.6;g.stroke();g.strokeStyle=lkT().sel;g.lineWidth=1.4;g.stroke()}",
    "if(n.sel){if(PRVL.r)prvGlowNote(g,x,y,nw);else{rr(g,x,y+1,nw,PR.rh-2,2);g.strokeStyle='rgba(0,0,0,.6)';g.lineWidth=2.6;g.stroke();g.strokeStyle=lkT().sel;g.lineWidth=1.4;g.stroke()}}/* task PRV 7: selected notes glow */")
# stronger halo under selected notes (the light source)
rep("const h=lkT().sel3||'245,200,76';g.fillStyle='rgba('+h+',.07)';g.beginPath();for(const[x,y,w] of R)g.roundRect?g.roundRect(x-5,y-3,w+10,PR.rh+6,6):g.rect(x-5,y-3,w+10,PR.rh+6);g.fill();g.fillStyle='rgba('+h+',.11)';g.beginPath();for(const[x,y,w] of R)g.rect(x-2,y,w+4,PR.rh);g.fill()}",
    "const h=lkT().sel3||'245,200,76',ring=(e,a,q)=>{g.fillStyle='rgba('+h+','+a+')';g.beginPath();for(const[x,y,w] of R){if(g.roundRect)g.roundRect(x-e,y+1-e,w+2*e,PR.rh-2+2*e,q);else g.rect(x-e,y+1-e,w+2*e,PR.rh-2+2*e)}g.fill()};ring(9,.035,10);ring(6,.06,8);ring(3.5,.11,6);ring(1.5,.22,4)}")
rep("const PRVL={r:null};","""const PRVL={r:null};
function prvGlowNote(g,x,y,nw){/* task PRV 7: lit from inside: brighter body, a light top edge and a lit rim in the selection light, no outline */
  const B=lfPx(g,x,y+1,nw,PR.rh-2),h=lkT().sel3||'245,200,76';rr(g,B.x,B.y,B.w,B.h,2);g.fillStyle='rgba(255,255,255,.2)';g.fill();
  g.fillStyle='rgba(255,255,255,.7)';g.fillRect(B.x+2,B.y,Math.max(1,B.w-4),1.5);g.fillStyle='rgba('+h+',.85)';g.fillRect(B.x+2,B.y+B.h-1.5,Math.max(1,B.w-4),1.5)}
function prvVelSel(c,x,add){let hs=c.notes.filter(n=>Math.abs(KEYW+(n.s-PR.x)*PR.ppb-x)<5);if(!hs.length&&dsAC3())hs=dsP2VelHit(c,x);if(!hs.length||hs.some(n=>n.sel))return;if(!add)c.notes.forEach(q=>q.sel=false);hs.forEach(n=>n.sel=true);dirty=true}""")
rep("pd={k:'vel'};velAt(x,y,h);return}","pd={k:'vel'};prvVelSel(c,x,e.shiftKey);velAt(x,y,h);return}")
open(p,'w',encoding='utf-8').write(s);print('ok')
