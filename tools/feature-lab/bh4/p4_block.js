/* ===== task BH4 P4: BH3's drawing (look A, the lensed disk seen almost edge-on) replaces P3's simple picture. docs/black-hole-display.md.
   bhDisplay (task BH3's drop-in, pasted as it is from tools/bh-lab/bh-display.js between the marks below) paints into a kept
   OffscreenCanvas per display; it repaints only the rectangle that changed and returns 0 when nothing changed. The device frame
   (drawViz) then copies that canvas (one drawImage). P3's report store (BHP3.st, the nbMIn wrap) and its frame-scheduler hook stay;
   P4 adds bhp4Busy: frames are also kept while bhDisplay asked for the next one (k = 2: Hawking dots on their way, ring echoes).
   Moving parts between reports are drawn at most 60 times a second. Detail: full; cheap (lod 1) while this display's own drawing averages over 0.6 ms a frame (back to full under 0.25 ms), checked
   every 120 drawn frames so the still picture is not rebuilt often. bhp4Hole paints the resting hole for any parameter object
   (for task QS3's Quasar panel). ===== */
/* ----- begin tools/bh-lab/bh-display.js (task BH3; change it there and run tools/feature-lab/bh4/p4.py again) ----- */
@@BHDISPLAY@@
/* ----- end tools/bh-lab/bh-display.js ----- */
const BHP4={cache:new WeakMap(),tok:null,tokK:'',k2At:-1e9,lod:0,n:0,ms:0,dsum:0,dn:0,csum:0,cn:0,holes:new Map(),err:0};
/* colours for bhDisplay from the theme (one kept object; a new one only when the theme changed, which rebuilds the still picture once).
   The device panel stays dark in light themes (P2), so the dark display tokens are used. */
function bhp4Tok(){const L=window.LOOK||{},T=L.tm||{},bg=T.display||'#07080c',ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',k=bg+ink+mut+un;
  if(BHP4.tokK!==k){BHP4.tok={bg,ink,mut,unit:un,red:'rgb(255,96,78)',blue:'rgb(96,168,255)',hole:'#000000',grid:ink};BHP4.tokK=k}return BHP4.tok}
/* the device's values into the kept set object (no new object a frame) */
function bhp4Set(t,w,h,dpr,p){t.w=w;t.h=h;t.dpr=dpr;t.mass=+(p.mass??60);t.hor=+(p.hor??180);
  const hs=p.hsync||'Free';t.hlabel=hs==='Free'?'':(p.hnote||'1/8')+(hs==='Dotted'?' D':hs==='Triplet'?' T':'');
  t.shift=+(p.shift??7);t.bend=+(p.bend??1.5);t.blue=p.blue?1:0;t.sdir=p.sdir||'Right';t.dopp=+(p.dopp??30);t.orbits=+(p.orbits??0);
  t.pgap=+(p.pgap??40);t.pfade=+(p.pfade??12);t.pol=p.pol||'Black';t.lod=BHP4.lod;t.tok=bhp4Tok();return t}
function bhp4Off(){return typeof OffscreenCanvas==='function'?new OffscreenCanvas(1,1):document.createElement('canvas')}
/* frames are kept while bhDisplay wants the next one, only for a display the last device frame drew */
function bhp4Busy(now){return now-BHP4.k2At<120&&BHP3.vt-BHP3.drawnAt<50}
/* the device frame's call */
function bhp4Draw(g,w,h,f){if(!(w>=8&&h>=8))return;const t0=performance.now(),cv=g.canvas,dpr=cv.width/Math.max(1,w),s=BHP3.st.get(String(f.id)),nat=bhNative(),live=!!(nat&&s&&t0-s.at<1500);
  BHP3.drawnAt=t0;let c=BHP4.cache.get(cv);if(!c){c={o:bhp4Off(),set:{},k:0,sq:-2,at:-1e9};BHP4.cache.set(cv,c)}
  bhp4Set(c.set,w,h,dpr,f.p||{});
  /* the moving parts between reports (k = 2) are drawn at most 60 times a second; a new report or a knob is drawn at once */
  const sq=live?s.seq:-1,skip=c.k===2&&sq===c.sq&&t0-c.at<15.5;let k=0;if(!skip){k=bhDisplay(c.o,live?s.v:null,c.set,t0);c.k=k;c.sq=sq;if(k)c.at=t0}if(c.k===2)BHP4.k2At=t0;
  const t1=performance.now();g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(c.o,0,0);g.restore();
  /* the notes go on the display canvas after the copy, never on the kept one */
  if(!nat){g.fillStyle='rgba(7,8,12,.74)';g.fillRect(0,h/2-22,w,40);txt(g,'Black Hole plays in 421Thalamus only',w/2,h/2-6,'rgba(255,255,255,.88)',12,'center');
    txt(g,nbApi()?'Turn it on in View > Play Through 421Thalamus. Until then the sound passes through.':'It plays in the Fortuan 4:2:1 desktop app with 421Thalamus. Here the sound passes through.',w/2,h/2+10,'rgba(255,255,255,.6)',10,'center')}
  else if(!live)txt(g,'Waiting for sound',w/2,h-24,'rgba(255,255,255,.5)',9,'center');
  const t2=performance.now();
  /* counters (P3's names kept: paints = bhDisplay drew, blits = only the copy) */
  if(k){BHP3.paints++;BHP3.pms+=t2-t0;BHP4.ms+=t1-t0;BHP4.n++;BHP4.dsum+=t1-t0;BHP4.dn++;BHP4.csum+=t2-t1;BHP4.cn++}else{BHP3.blits++;BHP3.bms+=t2-t1}
  if(BHP4.n>=120){const a=BHP4.ms/BHP4.n;if(!BHP4.lod&&a>.6)BHP4.lod=1;else if(BHP4.lod&&a<.25)BHP4.lod=0;BHP4.n=0;BHP4.ms=0}}
/* the resting hole of any parameter object, painted at (0,0,w,h) of g (g in points, sc device pixels a point). Kept per size and values
   (at most 4 kept). For task QS3 (Quasar's panel draws the very same hole). o.bare: without the read-out rows (Horizon, Mass at the top,
   Redshift, the key, Swallowed at the bottom: filled with the display colour). Returns the picture's geometry in points:
   {cx, cy, shadow (photon ring radius), horizon (1 r_s), top, bottom (the band between the read-out rows)}. */
function bhp4Hole(g,w,h,p,sc,o){if(!(w>=8&&h>=8))return null;sc=sc||1;const bare=!!(o&&o.bare),key=w+'x'+h+'@'+sc+'|'+(p.mass??'')+'|'+(p.hor??'')+(p.hsync||'')+(p.hnote||'')+'|'+(p.shift??'')+(p.bend??'')+(p.blue?1:0)+(p.sdir||'')+(p.dopp??'')+(p.orbits??'')+(p.pol||'')+'|'+bhp4Tok().bg+(bare?'|bare':'');
  let c=BHP4.holes.get(key);if(!c){if(BHP4.holes.size>=4){const k0=BHP4.holes.keys().next().value,oc=BHP4.holes.get(k0);try{bhDisplay.forget(oc.o)}catch(e){}BHP4.holes.delete(k0)}
    c={o:bhp4Off(),set:{}};bhp4Set(c.set,w,h,sc,p);c.set.lod=0;bhDisplay(c.o,null,c.set,performance.now());
    const st=bhDisplay.stat(c.o)||{};
    c.geo={cx:st.cx/sc,cy:st.cy/sc,shadow:st.shadow/sc,horizon:st.shadow/sc/2.6,top:st.bandTop/sc,bottom:st.bandBottom/sc};
    if(bare&&st.W){const x=c.o.getContext('2d');x.setTransform(1,0,0,1,0,0);x.globalAlpha=1;x.fillStyle=bhp4Tok().bg;x.fillRect(0,0,st.W,st.bandTop);x.fillRect(0,st.bandBottom,st.W,st.H-st.bandBottom)}
    BHP4.holes.set(key,c)}
  g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(c.o,0,0);g.restore();
  const r=c.geo;return{cx:r.cx,cy:r.cy,shadow:r.shadow,horizon:r.horizon,top:r.top,bottom:r.bottom}}
try{if(typeof VIZX==='object'&&FXDEF.bhole)VIZX.bhole=(g,w,h,f)=>{try{bhp4Draw(g,w,h,f)}catch(e){if(!BHP4.err){BHP4.err=1;console.warn('Black Hole display',e)}try{bhp3Draw(g,w,h,f)}catch(e2){}}}}catch(e){console.warn('task BH4 P4',e)}
setTimeout(()=>{try{if(typeof PX_HOOKS==='object'&&PX_HOOKS&&PX_HOOKS.busy&&!PX_HOOKS.busy.includes(bhp4Busy))PX_HOOKS.busy.push(bhp4Busy)}catch(e){console.error('task BH4 P4',e)}},0);
window.BH_HOOKS=Object.assign(window.BH_HOOKS||{},{hole:bhp4Hole,stat4:()=>({lod:BHP4.lod,drawMs:BHP4.dn?BHP4.dsum/BHP4.dn:0,copyMs:BHP4.cn?BHP4.csum/BHP4.cn:0,k2:performance.now()-BHP4.k2At<120,display:typeof bhDisplay==='function'})});
/* ===== end task BH4 P4 ===== */
