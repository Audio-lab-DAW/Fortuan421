#!/usr/bin/env python3
# task PRV 6 (Ilja, 13 Dec 07:13: "I don't really see a difference"): the selection light made visible, still quiet.
# Selected notes get a soft halo (the light source); notes within 40 px catch a tint and a lit top edge that fade with distance;
# velocities near a selected one get a tint and a brighter lit top edge (linear falloff instead of squared). Static, as before.
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:90],s.count(a))
    s=s.replace(a,b)
if 'task PRV 6' in s:
    print('already applied');raise SystemExit
rep("prvWaveBehind(g,c,t,w,gh);prvLitPrep(c);","prvWaveBehind(g,c,t,w,gh);prvLitPrep(c,g);")
rep("function prvLitPrep(c){PRVL.r=null;if(UI.prvLx===false||orxLite())return;const R=[];for(const n of c.notes){if(!n.sel||n.m)continue;if(R.length>=64){PRVL.r=null;return}R.push([KEYW+(n.s-PR.x)*PR.ppb,py(n.p),Math.max(3,n.l*PR.ppb-1)])}if(R.length)PRVL.r=R}",
    "function prvLitPrep(c,g){PRVL.r=null;if(UI.prvLx===false||orxLite())return;const R=[];for(const n of c.notes){if(!n.sel||n.m)continue;if(R.length>=64){PRVL.r=null;return}R.push([KEYW+(n.s-PR.x)*PR.ppb,py(n.p),Math.max(3,n.l*PR.ppb-1)])}if(!R.length)return;PRVL.r=R;\n"
    "  /* task PRV 6: the selected notes are the light: a soft halo under them */const h=lkT().sel3||'245,200,76';g.fillStyle='rgba('+h+',.07)';g.beginPath();for(const[x,y,w] of R)g.roundRect?g.roundRect(x-5,y-3,w+10,PR.rh+6,6):g.rect(x-5,y-3,w+10,PR.rh+6);g.fill();g.fillStyle='rgba('+h+',.11)';g.beginPath();for(const[x,y,w] of R)g.rect(x-2,y,w+4,PR.rh);g.fill()}")
rep("function prvLitNote(g,x,y,nw){const D=26;","function prvLitNote(g,x,y,nw){const D=40;")
rep("  if(b<.05)return;g.globalAlpha=.45*b*b;g.fillStyle='rgba('+(lkT().sel3||'245,200,76')+',1)';g.fillRect(x+1,y+1,Math.max(1,nw-2),1);g.globalAlpha=1}",
    "  if(b<.05)return;const B=lfPx(g,x,y+1,nw,PR.rh-2);g.fillStyle='rgba('+(lkT().sel3||'245,200,76')+',1)';g.globalAlpha=.16*b;rr(g,B.x,B.y,B.w,B.h,2);g.fill();g.globalAlpha=.85*b;g.fillRect(B.x+1,B.y,Math.max(1,B.w-2),1.5);g.globalAlpha=1}")
rep("k=d<160?1-d/160:0;if(k>b)b=k}return b*b};","k=d<160?1-d/160:0;if(k>b)b=k}return b};")
rep("if(li>.02&&m!=='stems'){/* lit by a selected velocity nearby: a faint edge of its light on the top */g.globalAlpha=a*.55*li;g.fillStyle=halo(1);g.fillRect(o.x,top-1,o.bw,1)}};",
    "if(li>.02){/* lit by a selected velocity nearby: a tint and a lit top edge (task PRV 6: stronger) */g.fillStyle=halo(1);if(m==='stems'){g.globalAlpha=a*.7*li;g.beginPath();g.arc(o.x+.75,top,3,0,7);g.fill()}else{if(m!=='lines'){g.globalAlpha=a*.14*li;g.fillRect(o.x,top,o.bw,bh)}g.globalAlpha=a*.85*li;g.fillRect(o.x,top-1,o.bw,1.5)}}};")
open(p,'w',encoding='utf-8').write(s);print('ok')
