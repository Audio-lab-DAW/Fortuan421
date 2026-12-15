/* ===== task CET (13 Dec 2026, Ilja): repeat tab + resize hairline on a hovered clip's ends.
   Ilja's picks from the two design rounds (https://claude.ai/artifact/2fVCZTMuLbrbfTwuLba6FL, round 2
   https://claude.ai/artifact/EyXftRoTZq4cZFuETfueru): no pads behind the handles and never black. Top: a small rounded tab that
   comes out of the clip's top corner, on the edge but mostly outside, top-aligned and filled like the clip so it reads as part of
   it; dragging it repeats the clip (task CRP). Below it: a hairline on the edge that resizes. While the tab is pulled it shows the
   repeat count (x2, x3) and the pointer stays visible. Tab size: small on thin or narrow clips, medium otherwise, large only when
   zoomed in very far. Repeat and resize work on each other in any order: the hairline of a repeated clip changes the length of
   every repeat (the count stays), instead of the outer edge always repeating.
   Drawn once per arrangement redraw in one pass after the clips (only the hovered or dragged clip, a few fills), never per frame
   by itself; the clip picture cache is untouched. UI.cetX=false brings the v1.359 edges back. */
const CET={k:'',al:1,fid:'',sz:{s:{w:13,h:13,o:9,r:3.5,f:9},m:{w:18,h:18,o:13,r:4.5,f:10.5},l:{w:24,h:24,o:18,r:6,f:13}},big:160,zw:9,ext:11};
const cetOn=()=>UI.cetX!==false&&chlOn();
/* the chain (one clip, or a repeat group) that shows tabs now, and what is being dragged */
function cetAct(){if(!cetOn())return null;
  if(ad&&ad.crp&&ad.t){const C=ad.crp;return{t:ad.t,ms:C.ms&&C.ms.length?C.ms:crpChain(ad.t,ad.c),drag:'rep',side:C.side==='l'?-1:1,C}}
  if(ad&&(ad.k==='cetr'||ad.k==='cetl')&&ad.t){return{t:ad.t,ms:ad.C?ad.C.ms:crpChain(ad.t,ad.c),drag:'res',side:ad.k==='cetl'?-1:1,C:ad.C}}
  if(ad||!hovC)return null;const f=findClip(hovC);if(!f||f.t.frz)return null;if(typeof WZ==='object'&&WZ.on&&WZ.c&&(WZ.c===f.c))return null;
  return{t:f.t,ms:crpChain(f.t,f.c)}}
/* geometry of both ends; null when the clip is too small or off screen */
function cetGeo(t,ms){const i=S.tracks.indexOf(t);if(i<0||HIDT.has(t)||!ms.length)return null;const c0=ms[0],cN=ms[ms.length-1],G0=clipGeom(i,c0),GN=clipGeom(i,cN);
  const W=GN.x+GN.w-G0.x;if(G0.h<16||W<24)return null;const z=G0.h<44||W<70?'s':(V.ppb>=CET.big&&G0.h>=80?'l':'m'),Z=CET.sz[z];
  /* 15 Dec (Ilja): exactly the header's height and top, so tab and header are one strip (no header: the old size) */
  let h=G0.top>0?G0.top:Z.h;h=Math.min(h,G0.h-4);
  const tab=(E,s)=>({x:s>0?E-(Z.w-Z.o):E-Z.o,y:G0.y,w:Z.w,h,E,s});
  return{i,c0,cN,G0,GN,Z,z,h,R:tab(GN.x+GN.w,1),L:tab(G0.x,-1)}}
/* the clip's own fill, so the tab reads as part of the clip (same layers as drawClip / chlSel) */
function cetFill(g,t,c,sel){const mu=c.mute||(t.mute&&!t.solo),col=mu?'#5b5f66':(TH.cmix?thMix(t.color):t.color);let ink;
  if(sel){let hb;try{hb=shade(col,CHL.hdr);ink=shade(col,-.74)}catch(e){hb='#e9e9ea';ink='#1a1a1c'}return{lay:[[hb,1]],ink,col,li:upClipInk(col)}}
  if(dsAC3()){const CA=(UI.clipA??60)/100*dsBody();return{lay:[[TH.bg||'#0a0a0c',1],['rgba(8,9,12,.3)',1],[col,mu?CA*.45:CA]],ink:upClipInk(col),col,li:upClipInk(col)}}
  const hb=TH.hd==='none'?col:shade(col,TH.hdk??-.3);return{lay:[[TH.bg||'#0a0a0c',1],[hb,mu?.5:.92]],ink:inkOn(hb),col,li:upClipInk(col)}}
function cetCount(C){const r=(C.B-C.A)/C.L,q=Math.round(r);return '×'+(Math.abs(r-q)<.03?q:r.toFixed(1))}
function cetTab(g,T,F,Z,state,txt,G){const s=T.s;let out=Z.o;
  if(txt){g.font='700 '+Z.f+'px Inter,system-ui,sans-serif';out=Math.max(out,g.measureText(txt).width+Z.w*.55)}
  /* 14 Dec (Ilja): no outline, the clip's own colour (selected = the selected header colour), and the tab runs ov px into the clip so it
     covers the clip's rounded corner and edge line: one shape growing out of the clip. Only the outer corners are round. */
  const ov=Math.max(6,(TH.cr??4)+2),x0=s>0?T.E-ov:T.E-out,w=ov+out,rad=s>0?[0,Z.r,Z.r,0]:[Z.r,0,0,Z.r],y=T.y,h=T.h;
  g.save();if(!cetCopy(g,T,G,x0,y,w,h,rad)){for(const[f,a]of F.lay){g.globalAlpha=a*CET.al;g.fillStyle=f;g.beginPath();g.roundRect(x0,y,w,h,rad);g.fill()}g.globalAlpha=1}
  const cx=T.E+s*out/2,cy=T.y+T.h/2;g.fillStyle=g.strokeStyle=F.ink;g.globalAlpha=(state==='dim'?.4:state==='on'?.9:.62)*CET.al;/* the colour of the header text (notes · bars) */
  if(txt){g.globalAlpha=.85*CET.al;g.textAlign='center';g.textBaseline='middle';g.fillText(txt,cx,cy+.5);g.textAlign='left';g.textBaseline='alphabetic'}
  else{g.lineWidth=Math.max(1.2,Z.w/12);const r=Math.max(2,Math.min((out-2-g.lineWidth)/2,(T.h-2-g.lineWidth)/2.5)),iy=cy+.2*r;/* the arrow lies fully inside the visible tab */
    g.lineCap='round';g.lineJoin='round';g.beginPath();g.arc(cx,iy,r,-.4*Math.PI,1.3*Math.PI);
    g.moveTo(cx+.48*r,iy-1.39*r);g.lineTo(cx+.17*r,iy-.91*r);g.lineTo(cx+.74*r,iy-.61*r);g.stroke()}
  g.restore()}
/* 15 Dec (Ilja, 4th ask: "the colour doesn't match the header, it needs to look like one"): the tab is filled with the header itself. One
   column of the clip's header, 3 px in from its end (past the rounded corner, clear of the name and the "bars" text), as it is on screen after
   every overlay (selection look, range tint, theme transparency), is stretched over the tab: a GPU copy inside the canvas, no pixel read-back.
   Returns false when there is no header to copy (thin clips, another canvas): then the computed fill is used. */
function cetCopy(g,T,G,x0,y,w,h,rad){if(!G||!(G.top>2)||g.canvas!==arr||UI.cetCopy===false)return false;
  const m=g.getTransform(),xs=T.s>0?G.x+G.w-cgHp()-3:G.x+3;if(xs<X0+1)return false;
  const sx=Math.floor(m.a*xs+m.e),sy=Math.round(m.d*G.y+m.f),sh=Math.max(1,Math.round(m.d*G.top)),dx=Math.floor(m.a*x0+m.e),dw=Math.ceil(m.a*(x0+w)+m.e)-dx;
  if(sx<0||sx>=arr.width||sy<0||sy+sh>arr.height||dw<1)return false;
  g.save();g.beginPath();g.roundRect(x0,y,w,h,rad);g.clip();g.setTransform(1,0,0,1,0,0);g.imageSmoothingEnabled=false;g.globalAlpha=1;g.globalCompositeOperation='source-over';
  g.drawImage(arr,sx,sy,1,sh,dx,sy,dw,sh);g.restore();return true}
function cetLine(g,G,T,F,state){const s=T.s,a=T.y+T.h+3,b=G.y+G.h-3;if(b-a<4)return;const x=s>0?T.E-2:T.E+1;g.save();
  if(state==='on'){if(!document.body.classList.contains('fxmin')){const wd=13,gr=g.createLinearGradient(T.E,0,T.E-s*wd,0);gr.addColorStop(0,F.li);gr.addColorStop(1,'rgba(0,0,0,0)');g.globalAlpha=.35*CET.al;g.fillStyle=gr;g.fillRect(s>0?T.E-wd:T.E,a,wd,b-a)}
    g.globalAlpha=CET.al;g.fillStyle=F.li;g.fillRect(s>0?T.E-3:T.E+1,a,2,b-a)}
  else{g.globalAlpha=(state==='dim'?.3:.6)*CET.al;g.fillStyle=F.li;g.fillRect(x,a,1,b-a)}g.restore()}
/* one pass after all clips */
function cetOver(g){const A=cetAct();if(!A){CET.fid='';return}const Q=cetGeo(A.t,A.ms);if(!Q){CET.fid='';return}
  /* 15 Dec (Ilja): no fade and no sliding, the whole tab is drawn at full strength in the same frame as the hover change (it looked like a scan). */
  const fid=A.ms[0].id;CET.fid=fid;CET.al=1;const sel=A.ms.some(m=>m.id===selC||SELCS.has(m.id));
  const F=cetFill(g,A.t,Q.c0,sel),hz=CET.k?CET.k.split('|'):null,hs=hz&&A.ms.some(m=>m.id===hz[0])?(hz[1]==='l'?-1:1):0,hzz=hs?hz[2]:'';
  g.save();g.beginPath();g.rect(X0,AY,arrW+40,1e5);g.clip();
  for(const T of[Q.R,Q.L]){if(T.s<0&&Q.G0.x<X0-1)continue;const G=T.s>0?Q.GN:Q.G0,isS=A.drag?A.side===T.s:hs===T.s,zon=A.drag||hzz;
    const st=k=>!zon?'idle':(isS&&zon===k?'on':'dim');cetLine(g,G,T,F,st('res'));
    /* 15 Dec (Ilja, 2nd ask): the tab must read as part of the clip, behind it, never over it. The fill is painted only OUTSIDE the clip's own rounded
       shape (even-odd clip, 0.75 px inset so no seam shows): it fills the notch of the clip's rounded corner and the part sticking out, and never
       covers the clip's name or wave. Both tabs are painted in this one pass, so they always appear in the same frame. */
    g.save();const cr=TH.cr??4,gw=G.w-(typeof cgHp==='function'?cgHp():0);g.beginPath();g.rect(G.x-80,G.y-60,gw+160,G.h+120);g.roundRect(G.x+.75,G.y+.75,Math.max(1,gw-1.5),Math.max(1,G.h-1.5),Math.max(0,cr-.75));g.clip('evenodd');
    cetTab(g,T,F,Q.Z,st('rep'),A.drag==='rep'&&isS&&A.C?cetCount(A.C):null,G);g.restore()}
  g.restore()}
/* 15 Dec: drawn after everything that lies over the clips (the range tint is drawn after the clips), so the copied header is the final one */
{const _u=thUnder;thUnder=function(g,w,h){try{cetOver(g)}catch(e){console.error('Fortuan clip edge tabs',e)}return _u.apply(this,arguments)}}
/* the CHL hover hint (dotted line, pads) is replaced */
{const _e=chlEdges;chlEdges=function(){if(cetOn())return;return _e.apply(this,arguments)}}
/* tab pick (Ilja 14 Dec: easier to grab from outside; selected clips win; nothing selected = the nearest one, no fight between touching clips).
   A tab's reach = its rectangle widened outward by CET.ext px. Candidates are the chain ends whose edge is within reach of the pointer.
   Order: a chain with a selected clip first (even if another unselected tab is nearer), then the smallest distance to the tab; the tab
   that has the pointer now gets a small bonus so two touching clips never flip back and forth. Runs on pointer moves only, on the few
   clips near the pointer in the tab band of one track row. */
function cetPick(x,y){if(ad||x<X0||y<AY)return null;const b=V.x+(x-X0)/V.ppb,rb=(CET.sz.l.w+CET.ext+6)/V.ppb,kk=CET.k?CET.k.split('|'):null;let best=null,bs=9,bd=1e9;
  for(let i=0;i<S.tracks.length;i++){const t=S.tracks[i];if(t.frz||HIDT.has(t))continue;const ry=AY+(TRY[i]??i*V.th)-V.y;if(y<ry-4||y>ry+46)continue;
    for(const c of t.clips){const e=c.start+c.len;if(Math.abs(b-c.start)>rb&&Math.abs(b-e)>rb)continue;if(typeof WZ==='object'&&WZ.on&&WZ.c===c)continue;
      const ms=crpChain(t,c),isR=c===ms[ms.length-1],isL=c===ms[0];if(!isR&&!isL)continue;const Q=cetGeo(t,ms);if(!Q)continue;
      const sel=ms.some(m=>m.id===selC||SELCS.has(m.id))?0:1;
      for(const T of[Q.R,Q.L]){if(T.s>0?!isR:!isL)continue;if(T.s<0&&Q.G0.x<X0-1)continue;
        const x0=T.x-(T.s<0?CET.ext:2),x1=T.x+T.w+(T.s>0?CET.ext:2);if(x<x0||x>x1||y<T.y-3||y>T.y+T.h+3)continue;
        const dx=Math.max(T.x-x,0,x-T.x-T.w),dy=Math.max(T.y-y,0,y-T.y-T.h);let d=Math.hypot(dx,dy)+Math.hypot(T.x+T.w/2-x,T.y+T.h/2-y)*.01;
        if(kk&&kk[0]===(T.s>0?Q.cN:Q.c0).id&&(kk[1]==='l')===(T.s<0))d-=2.5;
        if(sel<bs||(sel===bs&&d<bd)){bs=sel;bd=d;best={t,Q,T}}}}}
  return best}
/* hit test: a tab in reach first (they stick out over a neighbour), then the edge below the tab resizes */
{const _h=arrHit;arrHit=function(x,y){const r=_h.apply(this,arguments);if(!cetOn())return r;
  const P=cetPick(x,y);if(P)return{t:P.t,i:P.Q.i,c:P.T.s>0?P.Q.cN:P.Q.c0,G:P.T.s>0?P.Q.GN:P.Q.G0,b:r&&r.b,zone:P.T.s>0?'loopn':'loopl',pt:null};
  if(!r||!r.c||!r.G)return r;const z=r.zone;if(z!=='move'&&z!=='res'&&z!=='resl'&&z!=='loopn'&&z!=='loopl')return r;
  const ms=crpChain(r.t,r.c),Q=cetGeo(r.t,ms);if(!Q)return r;const grp=ms.length>1,G=r.G;
  const nr=r.c===Q.cN&&Q.R.E-x<CET.zw,nl=r.c===Q.c0&&x-Q.L.E<CET.zw,top=y<=Q.G0.y+Q.h+2;
  if(nr)r.zone=top?'loopn':grp?'cetr':'res';else if(nl)r.zone=top?'loopl':grp?'cetl':'resl';else r.zone='move';
  return r}}
try{CUR.cetr='ew-resize';CUR.cetl='ew-resize'}catch(e){}
/* hover: redraw only when the part under the pointer changes (tab, hairline, or neither) */
arr.addEventListener('pointermove',e=>{if(ad||!cetOn())return;try{const{x,y}=arrPt(e),H=arrHit(x,y);let k='';
  if(H&&H.c){const z=H.zone;if(z==='loopn'||z==='loopl')k=H.c.id+'|'+(z==='loopl'?'l':'r')+'|rep';else if(z==='res'||z==='resl'||z==='cetr'||z==='cetl')k=H.c.id+'|'+(z==='resl'||z==='cetl'?'l':'r')+'|res'}
  if(k!==CET.k){CET.k=k;dirty=true}}catch(er){}});
arr.addEventListener('pointerleave',()=>{if(CET.k){CET.k='';dirty=true}});
/* resizing a repeated clip: every repeat gets the new length, the number of repeats stays (Ilja: "they should work on each other") */
function cetStart(t,c,side){const C=crpStart(t,c,side>0?'r':'l');C.r=(C.B0-C.A0)/C.L;C.L0=C.L;C.O0=C.O;C.P0=C.P;C.tm0=JSON.parse(JSON.stringify(C.tmpl));return C}
function cetLay(C,b,alt){const r=C.r,L0=C.L0,au=!C.tm0.notes,full=au?fullBeats(C.tm0):Infinity;let L,O=C.O0;
  if(C.side==='r'){L=(b-C.A0)/r;L=snapA(C.A0+L,alt)-C.A0;L=Math.max(CRP.min,Math.min(L,full-O))}
  else{L=(C.B0-b)/r;L=C.B0-snapA(C.B0-L,alt);L=Math.max(CRP.min,L);O=C.O0+(L0-L);if(O<0){O=0;L=L0+C.O0}if(au)L=Math.min(L,full-O)}
  const tm=JSON.parse(JSON.stringify(C.tm0)),sh=O-C.O0;if(sh&&tm.env)for(const q in tm.env){const p=tm.env[q];if(Array.isArray(p))for(const o of p)o.b=Math.round((o.b-sh)*1e6)/1e6}
  tm.off=O;tm.len=L;C.tmpl=tm;C.L=L;C.O=O;
  if(C.side==='r'){C.A=C.A0;C.B=C.A0+r*L;C.P=C.A0-(C.A0-C.P0)*L/L0}else{C.B=C.B0;C.A=C.B0-r*L;C.P=C.A-(C.A0-C.P0)*L/L0}
  crpLay(C)}
arr.addEventListener('pointerdown',e=>{if(e.button!==0||!cetOn()||e.shiftKey||e.metaKey||e.ctrlKey)return;try{const{x,y}=arrPt(e);if(y<AY||x<X0)return;const H=arrHit(x,y);
  if(!H||!H.c||(H.zone!=='cetr'&&H.zone!=='cetl')||(H.t&&H.t.frz))return;e.stopImmediatePropagation();e.preventDefault();arr.setPointerCapture(e.pointerId);
  ad={k:H.zone,t:H.t,c:H.c,x0:x,b0:V.x+(x-X0)/V.ppb,moved:false,C:null};dirty=true}catch(er){console.error('Fortuan clip edge tabs',er)}},true);
arr.addEventListener('pointermove',e=>{if(!(ad&&(ad.k==='cetr'||ad.k==='cetl')))return;e.stopImmediatePropagation();try{const a=ad,{x}=arrPt(e);
  if(!a.C){if(Math.abs(x-a.x0)<3)return;if(LK.S!==S)lkBaseAll();pushUndo();a.C=cetStart(a.t,a.c,a.k==='cetr'?1:-1)}
  const C=a.C,b=V.x+(x-X0)/V.ppb,d=b-a.b0;cetLay(C,(C.side==='r'?C.B0:C.A0)+d,e.altKey);a.moved=true;dirty=true}catch(er){console.error('Fortuan clip edge tabs',er)}},true);
arr.addEventListener('pointerup',e=>{if(!(ad&&(ad.k==='cetr'||ad.k==='cetl')))return;const a=ad;ad=null;const C=a.C;dirty=true;if(!C)return;
  SELR=null;SELCS.clear();if(C.ms.length>1)for(const q of C.ms)SELCS.add(q.id);selC=(C.ms[0]||a.c).id;changed(false)},true);
/* 15 Dec (Ilja, 3rd ask: "they still scan in"). Root cause, found in a frame-by-frame recording of a real pointer path: a hover only changes the
   hovered clip, so the view engine (task UV, uvPrep 'edit' mode) repaints just that clip's box plus 5 px, and the tabs, which stick out 9 to 18 px,
   were cut to a 5 px stub until some later full redraw drew the rest (the scan). The same box was too small to wipe a tab away on leave. Fix: the
   boxes of the chain that shows tabs are widened by the tab's reach (CET.uvM px each side), so the frame the hover changes repaints both whole
   tabs, and the frame it ends wipes them. Every clip of the chain is widened, so a repeat chain's far tab is repainted too. */
CET.uvM=48;
{const _u=uvClips;uvClips=function(){const m=_u.apply(this,arguments);try{const A=cetAct();if(A){const M=CET.uvM;for(const c of A.ms){const a=m.get(c.id);if(a){const b=a.slice();b[0]-=M;b[2]+=2*M;b[4]+='|cet';m.set(c.id,b)}}}}catch(e){console.error('Fortuan clip edge tabs',e)}return m}}
window.CET_HOOKS={state:()=>({k:CET.k,on:cetOn(),act:(()=>{const A=cetAct();if(!A)return null;const Q=cetGeo(A.t,A.ms);return Q?{n:A.ms.length,z:Q.z,R:Q.R,L:Q.L,drag:A.drag||null}:null})()})};
/* ===== end of task CET ===== */
