/* ===== task KRW (Ilja, 14 Dec 2026, 19:00 to 19:02): the dials of a device sit in ONE sunk-in screen per row, like the pan screens of the tracks.
   - A row = the dials of one container at the same height. Its screen is one element (i.krwR) behind them (z-index -1 in the container, which gets
     isolation), placed from the dials' boxes. Laid out only when the devices are drawn (renderFx) or change size (one ResizeObserver): never per frame.
   - Same walls as the track screens (dark crisp top wall with a short cast shadow, faint lit bottom wall, lip outside), plus a faint vignette.
     The light engine sees the row as a sunk-in screen (relief -1.5), so a lamp lights its far wall; the old round well of each dial is switched off
     inside rows (relief 0), so a device has one light receiver per row instead of one per dial.
   - The dials light the walls of their screen (Ilja 19:01): each dial's ::before throws its own colour on the walls round it, stronger the fuller the
     dial. Written in 8 steps and only when the step changes (krwHk, from paintCtl), so an LFO or automation costs a few small repaints a second, no
     layout and no light pass.
   - Lightest (body.fxmin, Ilja 19:01: "a normal square for the really light mode"): the same rows as plain flat squares, no walls, no glow, no light.
   - Off: UI.krwX=false (the dials as before). ===== */
const KRW={off:false,sig:'',q:0,ro:null,seen:new WeakSet(),pos:new WeakMap(),steps:8,reg:false};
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
  for(const [p,a0] of P){const cw=p.clientWidth||p.scrollWidth,ch=p.clientHeight||p.scrollHeight;
    const a=[];for(const o of a0){const k=o.k;if(k.offsetParent!==p||k.offsetWidth<4||k.offsetHeight<4)continue;o.x=k.offsetLeft;o.y=k.offsetTop;o.w=k.offsetWidth;o.h=k.offsetHeight;a.push(o)}
    if(!a.length)continue;
    a.sort((x,y)=>x.y-y.y||x.x-y.x);const rows=[];
    for(const o of a){let row=rows.find(R=>Math.abs(R.t-o.y)<6);if(!row){row={t:o.y,m:[]};rows.push(row)}row.m.push(o)}
    const geo=rows.map(R=>{R.m.sort((x,y)=>x.x-y.x);let x0=1e9,y0=1e9,x1=-1e9,y1=-1e9;for(const o of R.m){x0=Math.min(x0,o.x);y0=Math.min(y0,o.y);x1=Math.max(x1,o.x+o.w);y1=Math.max(y1,o.y+o.h)}
      x0=Math.max(0,x0-2);y0=Math.max(0,y0-1);x1=Math.min(cw,x1+2);y1=Math.min(ch,y1+1);
      return{m:R.m,x:Math.round(x0),y:Math.round(y0),w:Math.round(x1-x0),h:Math.round(y1-y0)}});
    plan.push({p,geo});sig+=geo.map(g=>g.x+','+g.y+','+g.w+','+g.h+'/'+g.m.length).join(';')+'|'}
  /* the dial grids and the dials too: a grid can reflow (4 to 5 dials a row) without the device changing size (Kick designer, 21:43), and
     a dial that grows (its value font arriving) moves the rows of a spaced-out grid (Hat designer). The observer only fires on a size change. */
  if(KRW.ro)for(const d of [...root.querySelectorAll(':scope>.dev'),...P.keys(),...[].concat(...P.values()).map(o=>o.k)])if(!KRW.seen.has(d)){KRW.seen.add(d);KRW.ro.observe(d)}
  /* write: each row screen lives inside the FIRST dial of its row (that dial is position:relative and makes no stacking context, so the
     screen's z-index -1 still lands behind the whole row). Not as a child of the grid: the device layout counts the grid's children to
     choose its rows (n=kn.children.length), and two extra children gave the Hat designer a third grid row and moved every dial (21:43). */
  const keep=new Set(plan.map(o=>o.p)),host=new Set();for(const o of plan)for(const g of o.geo)host.add(g.m[0].k);
  for(const p of root.querySelectorAll('.krwP'))if(!keep.has(p)){p.classList.remove('krwP','krwPs');for(const k of p.querySelectorAll(':scope>.kn'))k.classList.remove('krwF','krwL')}
  for(const e of root.querySelectorAll('.krwR'))if(!host.has(e.parentElement))e.remove();
  if(sig===KRW.sig&&[...host].every(k=>k.querySelectorAll(':scope>.krwR').length===1))return;KRW.sig=sig;
  for(const {p,geo} of plan){p.classList.add('krwP');if(KRW.pos.get(p))p.classList.add('krwPs');
    for(const g of geo){const h=g.m[0].k;let e=h.querySelector(':scope>.krwR');if(!e){e=document.createElement('i');e.className='krwR';e.setAttribute('aria-hidden','true');h.append(e)}
      const s=e.style;s.left=(g.x-g.m[0].x)+'px';s.top=(g.y-g.m[0].y)+'px';s.width=g.w+'px';s.height=g.h+'px';
      /* faint divider lines floating between the dials (Ilja 21:16): not reaching the top or bottom wall; worked out here once per layout */
      let D='';for(let j=1;j<g.m.length;j++){const a=g.m[j-1],b=g.m[j];D+=(D?',':'')+'linear-gradient(transparent,rgba(255,255,255,.075) 30%,rgba(255,255,255,.075) 70%,transparent) '+Math.round((a.x+a.w+b.x)/2-g.x)+'px 50%/1px 80% no-repeat'}
      if(D)s.setProperty('--krwD',D);else s.removeProperty('--krwD');
      g.m.forEach((o,j)=>{o.k.classList.toggle('krwF',j===0);o.k.classList.toggle('krwL',j===g.m.length-1)})}}
  try{LSP_HOOKS.refresh()}catch(e){}}
/* the dial's light on the walls, in steps (called by paintCtl for every dial paint) */
function krwHk(el,n,C){const a=C&&C.spec&&C.spec.bi?Math.abs(n-.5)*2:n,s=Math.round(Math.max(0,Math.min(1,a))*KRW.steps);if(el._krw===s)return;el._krw=s;el.style.setProperty('--krwA',(s/KRW.steps).toFixed(3))}
window.krwHk=krwHk;window.KRW_HOOKS={scan:krwScan,soon:krwSoon,off(v){KRW.off=!!v;KRW.sig='';krwScan()},state:()=>({sig:KRW.sig,rows:document.querySelectorAll('#fxin .krwR').length})};
{const _rf=renderFx;renderFx=function(){const r=_rf.apply(this,arguments);krwSoon();return r}}
{const st=document.createElement('style');st.id='krwCss';const W='html body:not(.krwOff) #fxin',C='color-mix(in srgb,var(--c,#ff9d2e) ';
 st.textContent=W+' .krwP{isolation:isolate}'+W+' .krwP.krwPs{position:relative}'+
  /* the row screen: the track pan screen's floor, lip and walls */
  W+' .krwR{position:absolute;z-index:-2;pointer-events:none;border-radius:3px;background:var(--krwD,none),#15171d;box-shadow:0 1px 0 rgba(255,255,255,.11),0 -.5px 0 rgba(0,0,0,.45)}'+
  W+' .krwR::after{content:"";position:absolute;inset:0;border-radius:inherit;pointer-events:none;'+
   /* 19:24 Ilja's picks from the effects page: glass edge (a hair-thin lit line inside the bottom wall, a faint sheen under the top wall), the vignette,
     wall shade (each wall shades the screen a little further in) and picture under the glass (the top wall's shadow reaches further down). All fixed: drawn once. */
   'background:linear-gradient(to top,rgba(255,255,255,.075) 0,rgba(255,255,255,.075) .8px,transparent 1.6px),linear-gradient(to bottom,transparent 1px,rgba(255,255,255,.03) 1.5px,transparent 6px),radial-gradient(ellipse 75% 90% at 50% 46%,transparent 55%,rgba(0,0,0,.07) 80%,rgba(0,0,0,.15) 100%),'+
   /* wall shade + picture under the glass as plain gradients (not blurred shadows: a moving dial re-rasters what lies under it, and gradients are far cheaper) */
   'linear-gradient(to bottom,rgba(0,0,0,.3) 0,rgba(0,0,0,.14) 4px,rgba(0,0,0,.05) 8px,transparent 12px),linear-gradient(to top,rgba(0,0,0,.14) 0,rgba(0,0,0,.05) 3px,transparent 7px),'+
   'linear-gradient(to right,rgba(0,0,0,.16) 0,rgba(0,0,0,.05) 3px,transparent 8px),linear-gradient(to left,rgba(0,0,0,.16) 0,rgba(0,0,0,.05) 3px,transparent 8px);'+
   'box-shadow:inset 0 0 0 .5px rgba(0,0,0,.6),inset 0 1px 0 0 rgba(0,0,0,.6),inset 0 -1px 0 0 rgba(255,255,255,.08),inset 0 3px 2.5px -1.5px rgba(0,0,0,.55),inset 0 6px 5px -4px rgba(0,0,0,.3),inset 1.5px 0 1.5px -1px rgba(0,0,0,.4),inset -1.5px 0 1.5px -1px rgba(0,0,0,.4)}'+
  /* inside a row the dial is drawn straight on the screen: no round well of its own */
  W+' .krwP>.kn>svg{background:none!important;box-shadow:none!important}'+W+' .krwP>.kn{position:relative}'+
  /* the dial's light on the screen's walls (Ilja 21:14): a pool of light on the bottom and top wall, brightest straight above and below the dial and
     falling off like real light toward the corners; the pools of neighbours overlap (the ::before reaches 18 px past each side) so a row reads as one
     lit wall instead of segments. The row's first and last dial also light the end walls. Inside the screen only a very faint glow. z-index -1: above
     the screen (-2) and its walls, below every dial, so a neighbour's light never tints a label. Same 8 steps, no light pass. */
  W+' .krwP>.kn::before{content:"";position:absolute;z-index:-1;inset:0 -18px;pointer-events:none;background:radial-gradient(50% 9px at 50% 100%,'+C+'calc(85% * var(--krwA,0)),transparent),'+C+'calc(38% * var(--krwA,0)),transparent) 38%,'+C+'calc(7% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(50% 7px at 50% 0,'+C+'calc(62% * var(--krwA,0)),transparent),'+C+'calc(28% * var(--krwA,0)),transparent) 38%,'+C+'calc(9% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(42% 40% at 50% 58%,'+C+'calc(7% * var(--krwA,0)),transparent),transparent)}'+
  W+' .krwP>.kn.krwF::before{inset:0 -18px 0 -2px;background:radial-gradient(50% 9px at calc(50% - 8px) 100%,'+C+'calc(85% * var(--krwA,0)),transparent),'+C+'calc(38% * var(--krwA,0)),transparent) 38%,'+C+'calc(7% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(50% 7px at calc(50% - 8px) 0,'+C+'calc(62% * var(--krwA,0)),transparent),'+C+'calc(28% * var(--krwA,0)),transparent) 38%,'+C+'calc(9% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(7px 48% at 0 52%,'+C+'calc(70% * var(--krwA,0)),transparent),'+C+'calc(32% * var(--krwA,0)),transparent) 38%,'+C+'calc(6% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(42% 40% at calc(50% - 8px) 58%,'+C+'calc(7% * var(--krwA,0)),transparent),transparent)}'+
  W+' .krwP>.kn.krwL::before{inset:0 -2px 0 -18px;background:radial-gradient(50% 9px at calc(50% + 8px) 100%,'+C+'calc(85% * var(--krwA,0)),transparent),'+C+'calc(38% * var(--krwA,0)),transparent) 38%,'+C+'calc(7% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(50% 7px at calc(50% + 8px) 0,'+C+'calc(62% * var(--krwA,0)),transparent),'+C+'calc(28% * var(--krwA,0)),transparent) 38%,'+C+'calc(9% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(7px 48% at 100% 52%,'+C+'calc(70% * var(--krwA,0)),transparent),'+C+'calc(32% * var(--krwA,0)),transparent) 38%,'+C+'calc(6% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(42% 40% at calc(50% + 8px) 58%,'+C+'calc(7% * var(--krwA,0)),transparent),transparent)}'+
  W+' .krwP>.kn.krwF.krwL::before{inset:0 -2px;background:radial-gradient(50% 9px at 50% 100%,'+C+'calc(85% * var(--krwA,0)),transparent),'+C+'calc(38% * var(--krwA,0)),transparent) 38%,'+C+'calc(7% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(50% 7px at 50% 0,'+C+'calc(62% * var(--krwA,0)),transparent),'+C+'calc(28% * var(--krwA,0)),transparent) 38%,'+C+'calc(9% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(7px 48% at 0 52%,'+C+'calc(70% * var(--krwA,0)),transparent),'+C+'calc(32% * var(--krwA,0)),transparent) 38%,'+C+'calc(6% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(7px 48% at 100% 52%,'+C+'calc(70% * var(--krwA,0)),transparent),'+C+'calc(32% * var(--krwA,0)),transparent) 38%,'+C+'calc(6% * var(--krwA,0)),transparent) 68%,transparent),radial-gradient(42% 40% at 50% 58%,'+C+'calc(7% * var(--krwA,0)),transparent),transparent)}'+
  /* Lightest: plain flat squares */
  'html body.fxmin:not(.krwOff) #fxin .krwR{box-shadow:none;background:#15171d}html body.fxmin:not(.krwOff) #fxin .krwR::after,html body.fxmin:not(.krwOff) #fxin .krwP>.kn::before{display:none}'+
  'html body.krwOff #fxin .krwR{display:none}';
 document.head.appendChild(st)}
/* ===== end task KRW ===== */
