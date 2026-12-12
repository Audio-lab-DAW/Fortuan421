#!/usr/bin/env python3
"""task LGL (12 Dec 2026, Ilja): Logic-style loop band on the ruler, white loop lines behind the clips,
a Logic playhead (hairline + small see-through marker) as the default, and the grid only over the tracks.
Idempotent: run on a fresh index.html."""
import sys,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if '/*LGL-1*/' in s:
    print('already applied');sys.exit(0)
def rep(old,new,count=1):
    global s
    n=s.count(old)
    assert n==count,(n,old[:120])
    s=s.replace(old,new)

# 1. the loop band on the ruler: solid top half, no outline, faint handles, faded diagonals outside
i=s.index('function drawLoopRuler(g,w){')
j=s.index('let LOOPHOV=null;',i)
s=s[:i]+r'''/*LGL-1*/ /* task LGL (Ilja, 12 Dec): the loop looks like Logic: one solid colour over the top half of the ruler (bar numbers turn black on it), no outline,
   faint handles at both ends, faded diagonal lines over the rest of the top half; the lower half (ticks, time) stays as it is */
const LGL={x1:null,x2:null,on:false,bh:()=>Math.round(RUL*.55)};
function lglInk(x,c){return LGL.x1!=null&&LGL.on&&x>=LGL.x1&&x<LGL.x2?'#16140e':c}
function lglHatch(g,xa,xb,bh,on){if(xb<=xa)return;g.save();g.beginPath();g.rect(xa,TY+.001,xb-xa,bh);g.clip();g.strokeStyle=on?'rgba(255,255,255,.075)':'rgba(255,255,255,.045)';g.lineWidth=1;g.beginPath();
  for(let x=Math.floor((xa-bh)/7)*7;x<xb;x+=7){g.moveTo(x,TY+bh);g.lineTo(x+bh,TY)}g.stroke();g.restore()}
function drawLoopRuler(g,w){LGL.x1=null;const P=loopX();if(!P)return;const{L,x1,x2}=P;const on=L.on,bh=LGL.bh();
  if(!document.body.classList.contains('fxmin')){lglHatch(g,X0,Math.min(w,x1),bh,on);lglHatch(g,Math.max(X0,x2),w,bh,on)}
  if(x2<X0||x1>w)return;LGL.x1=x1;LGL.x2=x2;LGL.on=on;g.save();g.beginPath();g.rect(X0,TY,w-X0,RUL);g.clip();
  g.fillStyle=on?(TH.loopC||'#d6a92e'):'rgba(150,153,162,.34)';g.fillRect(x1,TY,x2-x1,bh);
  /* handles: a slightly darker strip inside each end, a little stronger under the mouse */
  const hv=LOOPHOV;for(const[x,dir,k] of[[x1,1,'a'],[x2,-1,'b']]){const big=hv===k,hw=big?5:3;g.fillStyle=big?'rgba(0,0,0,.32)':'rgba(0,0,0,.16)';g.fillRect(dir>0?x:x-hw,TY,hw,bh);
    g.fillStyle=big?'rgba(255,255,255,.55)':'rgba(255,255,255,.22)';g.fillRect(dir>0?x+hw:x-hw-1,TY+3,1,bh-6)}
  g.restore()}
'''+s[j:]

# 2. no LOOP pill: Logic shows only the band; a click on the band turns the loop on and off
rep('const SECTXT=[];let LOOPHIT=null;function drawLoopLabel(g,w){LOOPHIT=null;',
    'const SECTXT=[];let LOOPHIT=null;function drawLoopLabel(g,w){LOOPHIT=null;if(UI.lglPill!==true)return;/* task LGL: no pill, the band itself is the button */')
rep('inMid=P&&S.loopRange&&y>=TY&&y<TY+RUL&&x>P.x1+9&&x<P.x2-9,',
    'inMid=P&&S.loopRange&&y>=TY&&y<TY+LGL.bh()+2&&x>P.x1+9&&x<P.x2-9/* task LGL: top half only */,')
rep("ad={k:'loopmv',btn:inBtn,edge:","ad={k:'loopmv',btn:inBtn||inMid/* task LGL: a click on the band toggles the loop, like Logic */,edge:")
rep("else if(LOOPHIT&&x>=LOOPHIT.x&&x<=LOOPHIT.x+LOOPHIT.w)h='btn';else if(x>P.x1&&x<P.x2)h='mid'}",
    "else if(LOOPHIT&&x>=LOOPHIT.x&&x<=LOOPHIT.x+LOOPHIT.w)h='btn';else if(x>P.x1&&x<P.x2&&y<TY+LGL.bh()+2)h='mid'}")

# 3. loop lines: a thin white line down each side, behind the clips, only as far as the tracks go
i=s.index('function drawLoopLines(g,w,h,top){')
j=s.index('const SECH=19,',i)
s=s[:i]+r'''function drawLoopLines(g,w,h,top){const P=loopX();if(!P)return;const{L,x1,x2}=P;if(x2<X0||x1>w)return;const on=L.on,y0=top??AY,ye=top==null?Math.min(h,AY+TOTH-V.y):h;if(ye<=y0)return;g.save();g.beginPath();g.rect(X0,y0,w-X0,ye-y0);g.clip();
  g.fillStyle=on?'rgba(255,255,255,.62)':'rgba(255,255,255,.16)';const DPX=window.devicePixelRatio||1;
  for(const x of[x1,x2-1/DPX]){g.fillRect(Math.round(x*DPX)/DPX,y0,1/DPX,ye-y0)}g.restore()}
'''+s[j:]
rep('drawXfades(g,w,h);g.restore();drawLoopLines(g,w,h);drawCapGhost(g,w,h);','drawXfades(g,w,h);g.restore();drawCapGhost(g,w,h);')

# 4. grid only over the tracks (empty space below), and not left of the song start
rep('/* task DS-A1 (L5): bands, then hairlines */dsA1Bands(g,o);dsA1Lines(g,o)}',
    '/* task DS-A1 (L5): bands, then hairlines */lglGrid(g,o,w,h)}drawLoopLines(g,w,h);/* task LGL: behind the clips */')
rep('/* ==/DSA1-js== */',r'''/* task LGL (Ilja, 12 Dec): like Logic the grid covers only the tracks there are; below them and left of the song start is empty (track rows stay) */
function lglGrid(g,o,w,h){if(UI.lglGrid===false){dsA1Bands(g,o);dsA1Lines(g,o);return}const ye=Math.min(h,AY+TOTH-V.y),xl=Math.max(X0,X0+(0-V.x)*V.ppb);if(ye<=AY||xl>=w)return;
  g.save();g.beginPath();g.rect(xl,AY,w-xl,ye-AY);g.clip();o.h=ye-AY;dsA1Bands(g,o);dsA1Lines(g,o);g.restore()}
/* ==/DSA1-js== */''')

# 5. ruler numbers and top ticks turn dark on the loop band
rep('tk=(x,y,hh,a)=>{if(a<.01)return;g.globalAlpha=a;g.fillRect(','tk=(x,y,hh,a)=>{if(a<.01)return;g.globalAlpha=a;if(y===TY)g.fillStyle=lglInk(x,ink);g.fillRect(')
rep('g.fillStyle=ink;g.globalAlpha=a;g.fillRect(Math.round(x*DPX)/DPX,TY,hp,9);g.fillStyle=txt;g.fillText(i+1,x+4,TY+10);',
    'g.fillStyle=lglInk(x,ink);g.globalAlpha=a;g.fillRect(Math.round(x*DPX)/DPX,TY,hp,9);g.fillStyle=lglInk(x+4,txt);g.fillText(i+1,x+4,TY+10);')
rep('const x=X0+(b-V.x)*ppb,P=flat?null:barPos(b+1e-6);g.fillText(','const x=X0+(b-V.x)*ppb,P=flat?null:barPos(b+1e-6);g.fillStyle=lglInk(x+3,txt);g.fillText(')

# 6. Logic playhead: hairline with a small see-through marker in the lower half of the ruler; the default
rep("const PHSH=[['hair','Hairline',","const PHSH=[['logic','Logic','A hairline with a small see-through marker in the ruler (Logic). The default'],['hair','Hairline',")
rep("return{s:(p.s==='scan'?'hair':p.s)||'hair',","return{s:(p.s==='scan'?'hair':p.s)||'logic',")
rep("  if(s==='hair'){const k=(window.devicePixelRatio||1)*ZOOM,",r"""  if(s==='logic'){const k=(window.devicePixelRatio||1)*ZOOM,lw=(wd<=1&&!(UI.ph&&UI.ph.w)?(k>=1.5?3:2):1)/k+(wd-1);g.fillRect(Math.round((cx-lw/2)*k)/k,top,lw,H);
    /* task LGL: Logic's marker, a small rounded shield, see-through, sitting on the ticks */const o=H>60?LGL.bh():Math.max(0,Math.min(4,H-12)),y=top+o,hw=5.5,sh=6,pt=4.5;
    g.beginPath();g.moveTo(cx-hw+1.5,y);g.lineTo(cx+hw-1.5,y);g.quadraticCurveTo(cx+hw,y,cx+hw,y+1.5);g.lineTo(cx+hw,y+sh);g.lineTo(cx,y+sh+pt);g.lineTo(cx-hw,y+sh);g.lineTo(cx-hw,y+1.5);g.quadraticCurveTo(cx-hw,y,cx-hw+1.5,y);g.closePath();
    g.fillStyle='rgba(225,228,236,.38)';g.fill();g.strokeStyle='rgba(255,255,255,.5)';g.lineWidth=1;g.stroke();g.fillStyle=c;return}
  if(s==='hair'){const k=(window.devicePixelRatio||1)*ZOOM,""")
rep("if(!UI.phStd){","if(!UI.lglPh){const h=UI.ph||{};if(!h.s||h.s==='hair')UI.ph={...h,s:'logic'};UI.lglPh=1}/* task LGL: the Logic playhead is the main one (Ilja, 12 Dec) */if(!UI.phStd){")
open(p,'w',encoding='utf-8').write(s)
print('ok')
