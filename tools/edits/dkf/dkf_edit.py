#!/usr/bin/env python3
"""Task DKF (Ilja, 13 Dec 2026): very long clips fold in the clip dock and the loop dock.
A parked clip longer than 8 bars is drawn 8 bars wide, a docked loop longer than 16 bars 16 bars wide: the whole file squeezed in
(clean overview, cached picture), a pleated right edge and the real length. Only the picture is shorter: c.len, playing and copies
are unchanged. Edits the ODK block source and index.html the same way, so odk_edit.py keeps it.
python3 tools/edits/dkf/dkf_edit.py index.html tools/edits/odk/odk_block.js"""
import sys
R=[
# helpers, right before odkCH
("function odkCH(){",
 "/* task DKF (Ilja 13 Dec): very long clips fold. dkfLen = the beats a clip is drawn over in the clip dock (8 bars at most) or the loop dock (16 bars);\n"
 "   the real c.len stays for playing. A folded clip shows its whole file squeezed in, a pleated right edge and its real length. UI.dkfX=false = old look */\n"
 "const DKF={shelf:8,loop:16};\n"
 "function dkfOn(){return UI.dkfX!==false}\n"
 "function dkfLen(c,loop){const L=c&&c.len||4;if(!dkfOn())return L;const m=(loop?DKF.loop:DKF.shelf)*odkBar();return L>m+1e-6?m:L}\n"
 "function dkfFolded(c,loop){return dkfOn()&&!!c&&(c.len||0)>(loop?DKF.loop:DKF.shelf)*odkBar()+1e-6}\n"
 "/* the squeezed picture is kept in the shared clip picture cache (drawClipC); lanes:[0] keeps the track's automation hairlines off it */\n"
 "function dkfPic(g,t,c,G,w){const T=Object.create(t);T.lanes=[0];drawClipC(g,T,c,G,w)}\n"
 "function dkfBars(c){const n=c.len/odkBar();return(Math.abs(n-Math.round(n))<.05?Math.round(n):n.toFixed(1))+' bars'}\n"
 "/* the folded end: three pleats under the title bar (a few fills) and, when the clip has no title bar, a small tag with the real length */\n"
 "function dkfEnd(g,G,c){const fw=Math.max(6,Math.min(15,G.w*.18)),x0=G.x+G.w-fw,pw=fw/3;g.save();g.beginPath();rr(g,G.x,G.y,G.w,G.h,4);g.clip();\n"
 "  const y0=G.y+(G.top||0),hh=G.h-(G.top||0);g.fillStyle='rgba(6,8,12,.55)';g.fillRect(x0,y0,fw,hh);for(let i=0;i<3;i++){const x=x0+i*pw;g.fillStyle='rgba(255,255,255,.16)';g.fillRect(x,y0,pw*.45,hh);g.fillStyle='rgba(0,0,0,.35)';g.fillRect(x+pw*.45,y0,1,hh)}\n"
 "  if(!G.top&&G.h>=20&&G.w>=70){const s=dkfBars(c);g.font='600 8px Inter,system-ui,sans-serif';const tw=g.measureText(s).width+8,tx=x0-tw-3,ty=G.y+3;g.fillStyle='rgba(6,8,12,.62)';rr(g,tx,ty,tw,11,3);g.fill();g.fillStyle='rgba(255,255,255,.85)';g.textAlign='left';g.fillText(s,tx+4,ty+8.5)}\n"
 "  g.restore()}\n"
 "function odkCH(){"),
# odkClipLook: folded clips use the cached clip picture and get the folded end
("try{c.start=b;drawClip(g,T,c,G,X0+arrW)}catch(e){",
 "try{c.start=b;const F=dkfFolded(c,0)||(cw<c.len*V.ppb-1&&dkfOn());if(F&&t&&odkClipLook.cache)dkfPic(g,T,c,G,X0+arrW);else drawClip(g,T,c,G,X0+arrW);if(F)dkfEnd(g,G,c)}catch(e){"),
# clip dock width, home spots, parking, free spots, dragging: the drawn length
("sum+=it.c.len||4;","sum+=dkfLen(it.c);"),
("Math.max(2*bl,(it.c.len||4)+bl/2)","Math.max(2*bl,dkfLen(it.c)+bl/2)"),
("b=Math.max(-2*odkBase()+.001,Math.min(b,-c.len));const q=odkFree(b,odkYo(FT-(p.y-ch/2)),c.len);",
 "b=Math.max(-2*odkBase()+.001,Math.min(b,-dkfLen(c)));const q=odkFree(b,odkYo(FT-(p.y-ch/2)),dkfLen(c));"),
("b<it.b+it.c.len-1e-6","b<it.b+dkfLen(it.c)-1e-6"),
("Math.min(V.x+(p.x-X0)/V.ppb-D.dxB,-D.it.c.len)","Math.min(V.x+(p.x-X0)/V.ppb-D.dxB,-dkfLen(D.it.c))"),
# drawing the parked clips (cached picture only here, not for the carried copy)
("cw=Math.max(14,it.c.len*V.ppb),y=FT-it.yo;if(x>xr||x+cw<X0||y>yb||y+ch<AY)return;odkClipLook(g,odkTrk(it),it.c,x,y,cw,ch,it.b);",
 "cw=Math.max(14,dkfLen(it.c)*V.ppb),y=FT-it.yo;if(x>xr||x+cw<X0||y>yb||y+ch<AY)return;odkClipLook.cache=true;odkClipLook(g,odkTrk(it),it.c,x,y,cw,ch,it.b);odkClipLook.cache=false;"),
# the carried copy: folded while over the docks (left of the song start), real length over the song
("const cw=Math.max(14,c.len*V.ppb),x=p.x-(dxB||0)*V.ppb,y=p.y-ch/2,b=V.x+(x-X0)/V.ppb;",
 "const cw=Math.max(14,(p.x<X0+(0-V.x)*V.ppb?dkfLen(c,p.y>=FT):c.len)*V.ppb),x=p.x-(dxB||0)*V.ppb,y=p.y-ch/2,b=V.x+(x-X0)/V.ppb;"),
# drop box when the target is the loop dock
("rr(g,x+.5,y+2.5,c.len*V.ppb-1,th-6,4);g.fill();g.stroke();",
 "rr(g,x+.5,y+2.5,(T.dock?dkfLen(c,1):c.len)*V.ppb-1,th-6,4);g.fill();g.stroke();"),
# the loop dock grows only to the drawn length
("if(c){let L=c.len;for(const ek of odkEK(c))L=Math.max(L,odkEL(c,ek));",
 "if(c){let L=dkfLen(c,1);for(const ek of odkEK(c))L=Math.max(L,Math.min(odkEL(c,ek),DKF.loop*bl));"),
# docked loops: drawn length, cached picture + folded end when folded (the sweep line already follows the drawn width)
("G={x:x0,y:gy,w:c.len*V.ppb,","G={x:x0,y:gy,w:dkfLen(c,1)*V.ppb,"),
("try{c.start=L0;drawClip(g,t,c,G,w)}catch(e){}c.start=s0;",
 "try{c.start=L0;if(dkfFolded(c,1)){dkfPic(g,t,c,G,w);dkfEnd(g,G,c)}else drawClip(g,t,c,G,w)}catch(e){}c.start=s0;"),
]
for p in sys.argv[1:]:
    s=open(p,encoding='utf-8').read()
    for old,new in R:
        if new in s: continue
        n=s.count(old)
        if n!=1: raise SystemExit(p+': anchor found %d times: %s'%(n,old[:70]))
        s=s.replace(old,new)
    open(p,'w',encoding='utf-8').write(s)
    print('ok',p)
