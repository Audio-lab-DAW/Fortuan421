/* ===== task KRW (Ilja, 14 Dec 2026, 19:00 to 19:02): the dials of a device sit in ONE sunk-in screen per row, like the pan screens of the tracks.
   - A row = the dials of one container at the same height. Its screen is one element (i.krwR) behind them (z-index -1 in the container, which gets
     isolation), placed from the dials' boxes. Laid out only when the devices are drawn (renderFx) or change size (one ResizeObserver): never per frame.
   - Same walls as the track screens (dark crisp top wall with a short cast shadow, faint lit bottom wall, lip outside), plus a faint vignette.
     The light engine sees the row as a sunk-in screen (relief -1.5), so a lamp lights its far wall; the old round well of each dial is switched off
     inside rows (relief 0), so a device has one light receiver per row instead of one per dial.
   - The dials light the walls of their screen (Ilja 19:01): since 14 Dec 23:36 each dial is a lamp of the light engine (krwLamp below), brighter the fuller the
     dial. Written in 8 steps and only when the step changes (krwHk, from paintCtl), so an LFO or automation costs a few small repaints a second, no
     layout and no light pass.
   - Lightest (body.fxmin, Ilja 19:01: "a normal square for the really light mode"): the same rows as plain flat squares, no walls, no glow, no light.
   - Off: UI.krwX=false (the dials as before). ===== */
const KRW={n:0,lay:null,off:false,sig:'',q:0,ro:null,seen:new WeakSet(),pos:new WeakMap(),steps:8,reg:false};
function krwOn(){try{if(KRW.off||UI.krwX===false)return false}catch(e){}return true}
function krwSoon(){if(KRW.q)return;KRW.q=1;(window.pcuFirst||requestAnimationFrame)(()=>{KRW.q=0;try{krwScan()}catch(e){console.error('krw',e)}})}
function krwScan(){const root=document.getElementById('fxin');if(!root)return;const on=krwOn();document.body.classList.toggle('krwOff',!on);
  if(!KRW.reg&&window.LSP_HOOKS&&LSP_HOOKS.relief){KRW.reg=true;LSP_HOOKS.relief('#fxin .krwP>.kn>svg',0);LSP_HOOKS.relief('#fxin .krwR',-1.5)}
  if(!KRW.ro&&window.ResizeObserver){KRW.ro=new ResizeObserver(krwSoon);KRW.ro.observe(root)}
  /* read: every dial in a device, grouped by its container and its height. Measured in the container's own CSS pixels (offsetLeft/Top with the
     container as offsetParent): devices are scaled with CSS zoom, and screen rects (getBoundingClientRect) are in zoomed pixels, which put the
     screens in the wrong place on Ilja's Mac (21:43). A screen never reaches past its container (it would cover the sliders next to it). */
  const P=new Map();
  if(on)for(const k of root.querySelectorAll('.dev .kn')){if(k.closest('.lspL'))continue;const p=k.parentElement;let a=P.get(p);if(!a){a=[];P.set(p,a)}a.push({k})}
  for(const p of P.keys()){if(!KRW.pos.has(p))KRW.pos.set(p,getComputedStyle(p).position==='static');p.classList.add('krwP');if(KRW.pos.get(p))p.classList.add('krwPs')}
  const plan=[];let sig='';
  /* Ilja (15 Dec 00:47): the split look. The label is printed on the panel above (ink: it never moves), the dial has its own screen and the
     value under it its own screen. A dial with a label, a dial and a value gets krw2 BEFORE it is measured (its value moves down 2 px to make
     room for the gap between the two screens). Off: UI.krwSplit=false or KRW_HOOKS.split(false): one screen per row as before. */
  let split=true;try{split=UI.krwSplit!==false&&KRW.split!==false}catch(e){split=KRW.split!==false}
  for(const a0 of P.values())for(const o of a0){const k=o.k,two=split&&!!(k.querySelector(':scope>span')&&k.querySelector(':scope>svg')&&k.querySelector(':scope>output'));if(k.classList.contains('krw2')!==two)k.classList.toggle('krw2',two)}
  for(const [p,a0] of P){const cw=p.clientWidth||p.scrollWidth,ch=p.clientHeight||p.scrollHeight;
    const a=[];for(const o of a0){const k=o.k;if(k.offsetParent!==p||k.offsetWidth<4||k.offsetHeight<4)continue;o.x=k.offsetLeft;o.y=k.offsetTop;o.w=k.offsetWidth;o.h=k.offsetHeight;a.push(o)}
    if(!a.length)continue;
    a.sort((x,y)=>x.y-y.y||x.x-y.x);const rows=[];
    for(const o of a){let row=rows.find(R=>Math.abs(R.t-o.y)<6);if(!row){row={t:o.y,m:[]};rows.push(row)}row.m.push(o)}
    const geo=rows.map(R=>{R.m.sort((x,y)=>x.x-y.x);let x0=1e9,y0=1e9,x1=-1e9,y1=-1e9;for(const o of R.m){x0=Math.min(x0,o.x);y0=Math.min(y0,o.y);x1=Math.max(x1,o.x+o.w);y1=Math.max(y1,o.y+o.h)}
      x0=Math.max(0,x0-2);y0=Math.max(0,y0-1);x1=Math.min(cw,x1+2);y1=Math.min(ch,y1+1);
      const g={m:R.m,x:Math.round(x0),y:Math.round(y0),w:Math.round(x1-x0),h:Math.round(y1-y0)};
      /* split: the dial screen runs from under the labels to 3 px above the values, the value screen from 1 px above the values to under them */
      if(R.m.every(o=>o.k.classList.contains('krw2'))){let sb=-1e9,vt=1e9,vb=-1e9;for(const o of R.m){const sp=o.k.querySelector(':scope>span'),op=o.k.querySelector(':scope>output');
        sb=Math.max(sb,o.y+sp.offsetTop+sp.offsetHeight);vt=Math.min(vt,o.y+op.offsetTop);vb=Math.max(vb,o.y+op.offsetTop+op.offsetHeight)}
        const dt=Math.round(sb+.5),db=Math.round(vt-2.5),vt2=Math.round(vt-.5),vb2=Math.min(ch,Math.round(vb+.5));
        if(db-dt>8&&vb2-vt2>6){g.d={y:dt,h:db-dt};g.v={y:vt2,h:vb2-vt2}}}
      return g});
    plan.push({p,geo});sig+=geo.map(g=>g.x+','+g.y+','+g.w+','+g.h+'/'+g.m.length+(g.d?'s'+g.d.y+','+g.d.h+','+g.v.y+','+g.v.h:'')).join(';')+'|'}
  /* the dial grids and the dials too: a grid can reflow (4 to 5 dials a row) without the device changing size (Kick designer, 21:43), and
     a dial that grows (its value font arriving) moves the rows of a spaced-out grid (Hat designer). The observer only fires on a size change. */
  if(KRW.ro)for(const d of [...root.querySelectorAll(':scope>.dev'),...P.keys(),...[].concat(...P.values()).map(o=>o.k)])if(!KRW.seen.has(d)){KRW.seen.add(d);KRW.ro.observe(d)}
  /* write: each row screen lives inside the FIRST dial of its row (that dial is position:relative and makes no stacking context, so the
     screen's z-index -1 still lands behind the whole row). Not as a child of the grid: the device layout counts the grid's children to
     choose its rows (n=kn.children.length), and two extra children gave the Hat designer a third grid row and moved every dial (21:43). */
  const keep=new Set(plan.map(o=>o.p)),host=new Set();for(const o of plan)for(const g of o.geo){host.add(g.m[0].k);g.m[0].k._krwN=g.d?2:1}
  for(const p of root.querySelectorAll('.krwP'))if(!keep.has(p)){p.classList.remove('krwP','krwPs');for(const k of p.querySelectorAll(':scope>.kn')){k.classList.remove('krwF','krwL');for(const l of k.querySelectorAll(':scope>i.krwLp'))l.remove();for(const t of k.querySelectorAll(':scope>span,:scope>output,:scope>svg'))t.style.clipPath='';k._krwC=null}}
  for(const e of root.querySelectorAll('.krwR'))if(!host.has(e.parentElement))e.remove();
  if(sig===KRW.sig&&[...host].every(k=>k.querySelectorAll(':scope>.krwR').length===k._krwN))return;KRW.sig=sig;
  for(const {p,geo} of plan){p.classList.add('krwP');if(KRW.pos.get(p))p.classList.add('krwPs');
    for(const g of geo){const h=g.m[0].k;let e=h.querySelector(':scope>.krwR:not(.krwRv)'),e2=h.querySelector(':scope>.krwRv');if(!e){e=document.createElement('i');e.className='krwR';e.setAttribute('aria-hidden','true');h.append(e)}
      if(g.d&&!e2){e2=document.createElement('i');e2.className='krwR krwRv';e2.setAttribute('aria-hidden','true');h.append(e2)}else if(!g.d&&e2){e2.remove();e2=null}
      const s=e.style,G=g.d||g;s.left=(g.x-g.m[0].x)+'px';s.top=(G.y-g.m[0].y)+'px';s.width=g.w+'px';s.height=G.h+'px';
      if(e2){const t=e2.style;t.left=s.left;t.width=s.width;t.top=(g.v.y-g.m[0].y)+'px';t.height=g.v.h+'px'}
      /* faint divider lines floating between the dials (Ilja 21:16): not reaching the top or bottom wall; worked out here once per layout */
      let D='';for(let j=1;j<g.m.length;j++){const a=g.m[j-1],b=g.m[j];D+=(D?',':'')+'linear-gradient(transparent,rgba(255,255,255,.075) 30%,rgba(255,255,255,.075) 70%,transparent) '+Math.round((a.x+a.w+b.x)/2-g.x)+'px 50%/1px 80% no-repeat'}
      for(const x of [e,e2])if(x){if(D)x.style.setProperty('--krwD',D);else x.style.removeProperty('--krwD')}
      g.m.forEach((o,j)=>{o.k.classList.toggle('krwF',j===0);o.k.classList.toggle('krwL',j===g.m.length-1);krwLamp(o.k,e,e2||e)})}}
  try{LSP_HOOKS.refresh()}catch(e){}}
/* the dial's light on the walls, in steps (called by paintCtl for every dial paint) */
/* Ilja (14 Dec 23:36): no glow; each dial is a lamp of the light engine, like a lit screen, and lights the walls of its own row screen. The lamp
   (i.krwLp over the dial's arc, invisible) is laid out with the rest of the light (the #fxin room lists it; it lights only its own .krwR, no pool,
   no grain light). Its light uses the engine's live-lamp hook: the light is laid out once, and the dial's value only turns --lv-krwN C (its colour,
   from transparent at 0 to full at 1) on the room's light layer, in 8 steps and only when the step changes: no light pass while an LFO turns it. */
function krwCs(e){return getComputedStyle(e)}
/* Ilja (14 Dec 23:57): the whole screen gives light, so every lit thing on it is a lamp of its own and the wall shows what is next to it: the
   label's light on the top wall, the value's on the bottom wall, the arc's colour on all of them from further away (the engine mixes them by
   distance). The label and the value are steady, dim, in their own ink; the arc follows the dial's value. */
function krwMk(k,cls,row){let l=k.querySelector(':scope>i.'+cls);if(!l){l=document.createElement('i');l.className='krwLp '+cls;l.setAttribute('aria-hidden','true');k.append(l)}l._krwR=row;return l}
function krwBox(l,x,y,w,h){const s=l.style;s.left=Math.round(x)+'px';s.top=Math.round(y)+'px';s.width=Math.max(4,Math.round(w))+'px';s.height=Math.max(4,Math.round(h))+'px'}
/* a clip that keeps two bands of an element (one along it, the wall, and the element itself), joined by a hair-thin bridge 20 px outside it;
   bands are [from,to] in the element's own pixels, down the element (side 0) or across it (side 1); w is the element's size the other way */
/* the width of the screen's inside wall, the glossy slope that takes the light and the reflections (Ilja 00:44: thinner, more 3D) */
const KRWW=1.5;
function krwCut(w,A,B,side){const [a,b]=A[0]<B[0]?[A,B]:[B,A],P=side?[[a[0],-20],[a[1],-20],[a[1],-19.9],[b[0],-19.9],[b[0],-20],[b[1],-20],[b[1],w+20],[a[0],w+20]]
  :[[-20,a[0]],[w+20,a[0]],[w+20,a[1]],[-19.9,a[1]],[-19.9,b[0]],[w+20,b[0]],[w+20,b[1]],[-20,b[1]]];return 'polygon('+P.map(p=>p[0].toFixed(2)+'px '+p[1].toFixed(2)+'px').join(',')+')'}
function krwLamp(k,row,vrow){if(!k.querySelector(':scope>svg'))return;const sp=k.querySelector(':scope>span'),op=k.querySelector(':scope>output'),W=k.offsetWidth,
   /* exact (sub-pixel) places in the dial's own pixels: offsetTop rounds to whole pixels, which put the reflections a pixel or two below the wall */
   kr=k.getBoundingClientRect(),ks=kr.height/(k.offsetHeight||1)||1,yy=e=>{const r=e.getBoundingClientRect();return[(r.top-kr.top)/ks,(r.bottom-kr.top)/ks,(r.left-kr.left)/ks,(r.right-kr.left)/ks]},
   RR=row&&row.isConnected?yy(row):null,RV=vrow&&vrow.isConnected?yy(vrow):RR,two=vrow&&vrow!==row,
   t0=sp?sp.offsetTop+sp.offsetHeight:0,t1=op?op.offsetTop:k.offsetHeight,txt=(e,pw)=>{const w=Math.min(e.offsetWidth,W-4,(e.textContent||'').trim().length*pw+4);return[(W-w)/2,e.offsetTop+2,w,e.offsetHeight-4]};
  /* the arc: the round area between the label and the value; its strength is the dial's value */
  const a=krwMk(k,'krwLa',row);if(!a.dataset.lspLive)a.dataset.lspLive='krw'+(++KRW.n);{const d=Math.max(8,t1-t0-2);krwBox(a,(W-d)/2,(t0+t1-d)/2,d,d)}
  /* split: the label is ink on the panel, outside the screens: no lamp of its own and no reflection */
  if(two&&sp){const l=k.querySelector(':scope>i.krwLt');if(l)l.remove();sp.style.clipPath=''}
  if(!two&&sp&&sp.offsetHeight>5){const l=krwMk(k,'krwLt',row),cs=krwCs(sp);l.dataset.lspPow='.14';l.style.background=cs.color;krwBox(l,...txt(sp,5.4));
   /* and the label mirrors in the top wall (Ilja 00:22): the reflection is cut to the wall's 2 px by a clip, so it never shows inside the screen or past it */
   if(RR){const fs=parseFloat(cs.fontSize)||10,Y=yy(sp),H=Y[1]-Y[0],pt=Math.max(0,(H-fs)/2+fs*.03),d=Math.round(Y[0]-pt-RR[0]-KRWW);
    sp.style.setProperty('--krwRd',d+'px');sp.style.setProperty('--krwRp',pt.toFixed(2)+'px');sp.style.clipPath=krwCut(W,[RR[0]-Y[0],RR[0]-Y[0]+KRWW],[Math.max(pt-.4,RR[0]-Y[0]+KRWW),H+20],0)}}
  if(op&&op.offsetHeight>5){const l=krwMk(k,'krwLo',vrow||row),cs=krwCs(op);l.dataset.lspPow='.18';l.style.background=cs.color;krwBox(l,...txt(op,6.2));
   /* Ilja (15 Dec 00:07, 00:22): the value mirrors faintly in the bottom wall, the glossy plastic 2 px round the screen. A box reflection (painted
      with the text, no layer, no loop) with the glyphs' feet at the wall's top, cut by a clip to exactly the wall (the browser places reflections
      on whole pixels, so the clip, not the mask, sets the edges) */
   if(RV){const fs=parseFloat(cs.fontSize)||10,Y=yy(op),H=Y[1]-Y[0],pad=Math.max(0,(H-fs)/2+fs*.2),wt=RV[1]-KRWW-Y[0],d=Math.round(wt-H-pad)-1/* measured: the reflection lands about a pixel low; the clip trims any extra */;
    op.style.setProperty('--krwRd',d+'px');op.style.setProperty('--krwRp',pad.toFixed(2)+'px');op.style.clipPath=krwCut(W,[-20,Math.max(H-pad+.4,-19)],[Math.max(wt,H-pad+.4),wt+KRWW],0)}}
  /* the side walls mirror a dial only when its ring comes within 4 px of them (Ilja 00:22: "only when it comes close to the sides") */
  {const v=k.querySelector(':scope>svg'),X=RR&&yy(v),q=2;let side='',cut='';
   if(X&&k.classList.contains('krwF')&&X[2]+q-(RR[2]+KRWW)<4){side='left';v.style.setProperty('--krwSd',Math.round(X[2]-q-KRWW-RR[2])+'px');
    cut=krwCut(X[1]-X[0],[RR[2]-X[2],RR[2]-X[2]+KRWW],[Math.min(q-.4,RR[2]-X[2]+KRWW),X[3]-X[2]+20],1)}
   else if(X&&k.classList.contains('krwL')&&RR[3]-KRWW-(X[3]-q)<4){side='right';v.style.setProperty('--krwSd',Math.round(RR[3]-KRWW-X[3]-q)+'px');
    const w=X[3]-X[2];cut=krwCut(X[1]-X[0],[-20,Math.max(w-q+.4,RR[3]-KRWW-X[2])],[RR[3]-KRWW-X[2],RR[3]-X[2]],1)}
   if(side){v.dataset.krwS=side;v.style.clipPath=cut}else if(v.dataset.krwS){delete v.dataset.krwS;v.style.clipPath=''}}
  k._krwC=krwCs(k).getPropertyValue('--c').trim()||'#ff9d2e';k._krwS=-1;krwLv(k)}
/* how bright the arc's light is for a value: a steep curve (Ilja: at half much darker, at full clearly the brightest) */
function krwLv(k){const l=k.querySelector(':scope>i.krwLa');if(!l)return;const s=k._krw==null?0:k._krw;if(k._krwS===s)return;k._krwS=s;
  let lay=KRW.lay;if(!lay||!lay.isConnected)lay=KRW.lay=document.querySelector('#fxin>.lspL');if(!lay)return;const v=s/KRW.steps;
  lay.style.setProperty('--lv-'+l.dataset.lspLive+'C','color-mix(in srgb,'+k._krwC+' '+Math.round(100*v*v)+'%,transparent)')}
function krwHk(el,n,C){const a=C&&C.spec&&C.spec.bi?Math.abs(n-.5)*2:n,s=Math.round(Math.max(0,Math.min(1,a))*KRW.steps);if(el._krw===s)return;el._krw=s;if(el._krwC)krwLv(el)}
window.krwHk=krwHk;window.KRW_HOOKS={scan:krwScan,soon:krwSoon,split(v){KRW.split=v!==false;KRW.sig='';krwScan()},off(v){KRW.off=!!v;KRW.sig='';krwScan()},state:()=>({sig:KRW.sig,rows:document.querySelectorAll('#fxin .krwR').length})};
{const _rf=renderFx;renderFx=function(){const r=_rf.apply(this,arguments);krwSoon();return r}}
{const st=document.createElement('style');st.id='krwCss';const W='html body:not(.krwOff) #fxin',C='color-mix(in srgb,var(--c,#ff9d2e) ';
 st.textContent=W+' .krwP{isolation:isolate}'+W+' .krwP.krwPs{position:relative}'+
  /* the row screen: the track pan screen's floor, lip and walls */
  W+' .krwR{position:absolute;z-index:-2;pointer-events:none;border-radius:3px;background:var(--krwD,none),#15171d;box-shadow:0 -.5px 0 rgba(0,0,0,.5),0 .75px 0 rgba(255,255,255,.06)}'+
  'html body #fxin .lspL i.krwH{opacity:.6!important}'+/* Ilja 00:44: the light on the screen wall is see-through, the wall shows under it */
  W+' .krwR::after{content:"";position:absolute;inset:0;border-radius:inherit;pointer-events:none;'+
   /* 19:24 Ilja's picks from the effects page: glass edge (a hair-thin lit line inside the bottom wall, a faint sheen under the top wall), the vignette,
     wall shade (each wall shades the screen a little further in) and picture under the glass (the top wall's shadow reaches further down). All fixed: drawn once. */
   'background:linear-gradient(to bottom,transparent 1px,rgba(255,255,255,.03) 1.5px,transparent 6px),radial-gradient(ellipse 75% 90% at 50% 46%,transparent 55%,rgba(0,0,0,.07) 80%,rgba(0,0,0,.15) 100%),'+
   /* wall shade + picture under the glass as plain gradients (not blurred shadows: a moving dial re-rasters what lies under it, and gradients are far cheaper) */
   'linear-gradient(to bottom,rgba(0,0,0,.3) 0,rgba(0,0,0,.14) 4px,rgba(0,0,0,.05) 8px,transparent 12px),linear-gradient(to top,rgba(0,0,0,.14) 0,rgba(0,0,0,.05) 3px,transparent 7px),'+
   'linear-gradient(to right,rgba(0,0,0,.16) 0,rgba(0,0,0,.05) 3px,transparent 8px),linear-gradient(to left,rgba(0,0,0,.16) 0,rgba(0,0,0,.05) 3px,transparent 8px);'+
   /* Ilja (15 Dec 00:22, 00:44): the screen's inside edge is a 1.5 px slope of glossy plastic all round, lit from above like a real recess: the top wall
     faces down and lies in shade, the bottom wall faces up and catches the room light, the sides between. Each wall is shaded across its width (lighter
     at the rim, darker where it meets the glass), with a hair-thin specular lip on the bottom rim and a dark crease at the foot, so it reads as an
     edge with depth, not a flat line. The light and the reflections lie on it. Plain box-shadows: drawn once */
   'box-shadow:inset 0 -.5px 0 0 rgba(255,255,255,.09),inset 0 -.9px 0 0 rgba(255,255,255,.04),inset 0 -1.5px 0 0 rgba(255,255,255,.045),'+
   'inset 0 .6px 0 0 rgba(0,0,0,.22),inset 0 1.5px 0 0 rgba(0,0,0,.3),inset .6px 0 0 0 rgba(255,255,255,.02),inset -.6px 0 0 0 rgba(255,255,255,.02),'+
   'inset 1.5px 0 0 0 rgba(255,255,255,.018),inset -1.5px 0 0 0 rgba(255,255,255,.018),inset 0 0 0 2px rgba(0,0,0,.32),inset 0 3px 2.5px -1.5px rgba(0,0,0,.55),inset 0 6px 5px -4px rgba(0,0,0,.3),inset 1.5px 0 1.5px -1px rgba(0,0,0,.4),inset -1.5px 0 1.5px -1px rgba(0,0,0,.4)}'+
  /* inside a row the dial is drawn straight on the screen: no round well of its own */
  W+' .krwP>.kn>svg{background:none!important;box-shadow:none!important}'+W+' .krwP>.kn{position:relative}'+
  /* the dial's lamp: laid out by the light engine, never seen itself */
  W+' .krwP>.kn>output{-webkit-box-reflect:below var(--krwRd,0px) linear-gradient(transparent calc(100% - var(--krwRp,4px) - 4px),rgba(0,0,0,.08) calc(100% - var(--krwRp,4px) - 4px),rgba(0,0,0,.3) calc(100% - var(--krwRp,4px)),rgba(0,0,0,.3))/* the mask lies on the text before it is mirrored: its bottom is the top of the reflection */}'+
  W+' .krwP>.kn>svg[data-krw-s=left]{-webkit-box-reflect:left var(--krwSd,0px) linear-gradient(to right,rgba(0,0,0,.22),rgba(0,0,0,.22) 2px,rgba(0,0,0,.06) 6px,transparent 6px)}'+
  W+' .krwP>.kn>svg[data-krw-s=right]{-webkit-box-reflect:right var(--krwSd,0px) linear-gradient(to left,rgba(0,0,0,.22),rgba(0,0,0,.22) 2px,rgba(0,0,0,.06) 6px,transparent 6px)}'+
  /* split (Ilja 00:47): the value steps 2 px down so a strip of panel shows between the dial screen and the value screen; the label is printed ink */
  W+' .krwP>.kn.krw2>output{margin-top:2px}'+W+' .krwP>.kn.krw2>span{-webkit-box-reflect:none!important}'+
  W+' .krwP>.kn:not(.krw2)>span{-webkit-box-reflect:above var(--krwRd,0px) linear-gradient(rgba(0,0,0,.32),rgba(0,0,0,.32) var(--krwRp,4px),rgba(0,0,0,.08) calc(var(--krwRp,4px) + 4px),transparent calc(var(--krwRp,4px) + 4px))}'+
  W+' .krwP>.kn>i.krwLp{position:absolute;pointer-events:none;border-radius:3px;background:var(--c,#ff9d2e);opacity:0}'+W+' .krwP>.kn>i.krwLa{border-radius:50%}'+
  /* Lightest: plain flat squares */
  'html body.fxmin:not(.krwOff) #fxin .krwR{box-shadow:none;background:#15171d}html body.fxmin:not(.krwOff) #fxin .krwR::after{display:none}html body.fxmin #fxin .krwP>.kn>output,html body.fxmin #fxin .krwP>.kn>span,html body.fxmin #fxin .krwP>.kn>svg{-webkit-box-reflect:none}'+
  'html body.krwOff #fxin .krwR{display:none}';
 document.head.appendChild(st)}
/* ===== end task KRW ===== */
