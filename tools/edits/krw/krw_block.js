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
   - Only for tests: KRW_HOOKS.off(true). ===== */
const KRW={n:0,lay:null,off:false,sig:'',q:0,ro:null,seen:new WeakSet(),pos:new WeakMap(),steps:8,reg:false};
function krwOn(){return !KRW.off}
/* Ilja (15 Dec 12:52): the old dials flashed for about a quarter of a second. renderFx often runs inside a frame callback (track select, the frame
   batch), and the layout was asked for with requestAnimationFrame, which then landed in the NEXT frame: one frame was painted with the fresh
   dials not yet in their screens (the old round wells, no screens, the values 2 px higher). On a busy frame that frame stays up for 250 ms.
   Now the layout runs as a microtask (after renderFx and all its wrappers, before anything is painted), and the ResizeObserver lays out
   in its own callback (it runs after layout, before paint). Same work as before, only never a frame late. */
function krwRun(){KRW.q=0;try{krwScan()}catch(e){console.error('krw',e)}}
function krwSoon(){if(KRW.q)return;KRW.q=1;queueMicrotask(krwRun)}
/* a dial put into a device without renderFx (a device that redraws only its own dials) is laid out the same way: one observer on #fxin that
   only looks at added and removed elements, never at text (the values) or at the light layer */
function krwMut(R){if(KRW.q)return;for(const r of R){const t=r.target;if(t.nodeType!==1||t.closest('.lspL,.krwR,.krwMw'))continue;
  for(const L of [r.addedNodes,r.removedNodes])for(const n of L)if(n.nodeType===1&&(n.classList.contains('kn')||n.classList.contains('dev')||n.firstElementChild&&n.querySelector('.kn'))){krwSoon();return}}}
function krwScan(){const root=document.getElementById('fxin');if(!root)return;const on=krwOn();document.body.classList.toggle('krwOff',!on);
  if(!KRW.reg&&window.LSP_HOOKS&&LSP_HOOKS.relief){KRW.reg=true;LSP_HOOKS.relief('#fxin .krwP>.kn>svg',0);LSP_HOOKS.relief('#fxin .krwR',-2.5)}
  if(!KRW.ro&&window.ResizeObserver){KRW.ro=new ResizeObserver(()=>{if(!KRW.q)krwScan()});KRW.ro.observe(root)}
  if(!KRW.mo&&window.MutationObserver){KRW.mo=new MutationObserver(krwMut);KRW.mo.observe(root,{childList:true,subtree:true})}
  /* read: every dial in a device, grouped by its container and its height. Measured in the container's own CSS pixels (offsetLeft/Top with the
     container as offsetParent): devices are scaled with CSS zoom, and screen rects (getBoundingClientRect) are in zoomed pixels, which put the
     screens in the wrong place on Ilja's Mac (21:43). A screen never reaches past its container (it would cover the sliders next to it). */
  const P=new Map();
  if(on)for(const k of root.querySelectorAll('.dev .kn')){if(k.closest('.lspL'))continue;const p=k.parentElement;let a=P.get(p);if(!a){a=[];P.set(p,a)}a.push({k})}
  for(const p of P.keys()){if(!KRW.pos.has(p))KRW.pos.set(p,getComputedStyle(p).position==='static');p.classList.add('krwP');if(KRW.pos.get(p))p.classList.add('krwPs')}
  const plan=[];let sig='';
  /* Ilja (15 Dec 00:47): the split look. The label is printed on the panel above (ink: it never moves), the dial has its own screen and the
     value under it its own screen. A dial with a label, a dial and a value gets krw2 BEFORE it is measured (its value moves down to make room to make
     room for the gap between the two screens). Off: UI.krwSplit=false or KRW_HOOKS.split(false): one screen per row as before. */
  /* Ilja (15 Dec 05:40): the dial and its value are ONE screen (dials on top, values under them). Ilja 15 Dec 12:52: this is the only look; the
     earlier variants (two screens per dial, one plain screen per row) are removed. */
  const one=true;
  for(const a0 of P.values())for(const o of a0){const k=o.k,two=!!(k.querySelector(':scope>span')&&k.querySelector(':scope>svg')&&k.querySelector(':scope>output'));if(k.classList.contains('krw2')!==two)k.classList.toggle('krw2',two);if(!two&&(k._krwY||k._krwV||k._krwL||k._krwSc)){k._krwY=k._krwV=k._krwL=0;k._krwSc=1;for(const x of ['--krwY','--krwV','--krwL','--krwS'])k.style.removeProperty(x)}}
  /* Ilja (15 Dec 05:19): a label that is too wide for its dial (Duck amount) shrinks to 85 % and, if that is not enough, to 72 % (two lines grew upwards under the tab row and were cut), never an ellipsis.
     Three passes (clear, read, write) so layout is read once. */
  {const Ls=[];for(const a0 of P.values())for(const o of a0){const sp=o.k.querySelector(':scope>span');if(sp)Ls.push(sp)}
   for(const sp of Ls){if(sp.classList.contains('krwLs')||sp.classList.contains('krwL2')){sp.classList.remove('krwLs','krwL2');sp.style.removeProperty('--krwLh')}}
   const M=Ls.map(sp=>sp.scrollWidth>sp.clientWidth+.5?[sp,sp.offsetHeight]:null);
   for(const m of M)if(m)m[0].classList.add('krwLs');
   const N=M.map(m=>m&&m[0].scrollWidth>m[0].clientWidth+.5?m:null);
   for(const m of N)if(m){m[0].style.setProperty('--krwLh',m[1]+'px');m[0].classList.add('krwL2')}}
  for(const [p,a0] of P){const cw=p.clientWidth||p.scrollWidth,ch=p.clientHeight||p.scrollHeight;
    const a=[];for(const o of a0){const k=o.k;if(k.offsetParent!==p||k.offsetWidth<4||k.offsetHeight<4)continue;o.x=k.offsetLeft;o.y=k.offsetTop;o.w=k.offsetWidth;o.h=k.offsetHeight;a.push(o)}
    if(!a.length)continue;
    a.sort((x,y)=>x.y-y.y||x.x-y.x);const rows=[];
    for(const o of a){let row=rows.find(R=>Math.abs(R.t-o.y)<6);if(!row){row={t:o.y,m:[]};rows.push(row)}row.m.push(o)}
    const geo=rows.map((R,ri)=>{R.m.sort((x,y)=>x.x-y.x);let x0=1e9,y0=1e9,x1=-1e9,y1=-1e9;for(const o of R.m){x0=Math.min(x0,o.x);y0=Math.min(y0,o.y);x1=Math.max(x1,o.x+o.w);y1=Math.max(y1,o.y+o.h)}
      x0=Math.max(0,x0-2);y0=Math.max(0,y0-1);x1=Math.min(cw,x1+2);y1=Math.min(ch,y1+1);
      const g={m:R.m,x:Math.round(x0),y:Math.round(y0),w:Math.round(x1-x0),h:Math.round(y1-y0)};
      /* split: the dial screen runs from under the labels to 3 px above the values, the value screen from 1 px above the values to under them */
      /* split: each screen is sized round what it shows, with the same room above as below (Ilja 15 Dec 01:01: the ticks touched the wall, the
         values sat high). The value screen is centred on the figures' own height (cap top to baseline), the dial screen on the rings' drawn
         extent (ticks included); each ring is moved (a translate, no layout) to the centre of its screen. Measured once per layout. */
      /* Ilja (01:29): 3 to 4 px more room above and below in both screens. Devices that cannot grow (most have a fixed height) get it from the
         gap down to the next row: the room is the most that fits, up to KRWR, the same above and below; the value is moved down with a translate
         (no layout), like the ring. */
      /* Ilja (01:40): 3 px above and below each label, and a pixel more room in both screens. The row is laid out top to bottom inside its
         own band (from its top to the next row): 3, label, 3, dial screen, 2, value screen. Labels, rings and values move by translates (no
         layout change). When the band is short (most devices have a fixed height), the rings shrink a little (down to 80 %) before the room
         in the screens gives way. */
      if(R.m.every(o=>o.k.classList.contains('krw2'))){let gt=1e9,gb=-1e9,lt=1e9,lb=-1e9,ih=0;const C=[],V=[],L=[],hr=R.m[0].k.getBoundingClientRect(),ks=krwZ(R.m[0].k),Y=r=>(r-hr.top)/ks;
        /* all in the first dial's own pixels, from exact boxes (offsetTop rounds to whole pixels: the value screen came out a pixel off) */
        for(const o of R.m){const k=o.k,sp=k.querySelector(':scope>span'),op=k.querySelector(':scope>output'),v=k.querySelector(':scope>svg');
          const src=sp.getBoundingClientRect(),SH=src.height/ks,sfs=parseFloat(getComputedStyle(sp).fontSize)||11,sbl=Y(src.bottom)-((SH-sfs)/2+sfs*.2)-(k._krwL||0);lb=Math.max(lb,sbl);lt=Math.min(lt,sbl-.72*sfs);L.push([o,sbl]);
          const orc=op.getBoundingClientRect(),H=orc.height/ks,fs=parseFloat(getComputedStyle(op).fontSize)||11,fb=Y(orc.bottom)-((H-fs)/2+fs*.2)-(k._krwV||0);gb=Math.max(gb,fb);gt=Math.min(gt,fb-.72*fs);V.push([o,fb,(H-fs)/2+fs*.2]);
          const vr=v.getBoundingClientRect(),s0=k._krwSc||1,c0=Y((vr.top+vr.bottom)/2)-(k._krwY||0);
          let t=1e9,u=-1e9;for(const c of v.children){const r=c.getBoundingClientRect();if(r.width+r.height>0){t=Math.min(t,r.top);u=Math.max(u,r.bottom)}}
          if(t<u){const y0=k._krwY||0,m=(Y(t)+Y(u))/2-y0;ih=Math.max(ih,(Y(u)-Y(t))/s0);C.push([o,c0+(m-c0)/s0,c0])}}
        const B=(ri+1<rows.length?rows[ri+1].t-R.m[0].y-1:ch-R.m[0].y)-.5,lh=lb-lt,gh=gb-gt,
          fix=3+lh+3+2*(KRWL+1)+2+gh+2*(KRWL+1.5)+1,ex0=Math.max(0,Math.min(KRWR,(B-fix-.8*ih)/4)),
          /* Ilja (01:58): the numbers stay where they were; the labels go 3 px higher with more room under them; the rings are bigger (110 %),
             never shrunk, and may come close to the walls */
          vt2=3+lh+3+.8*ih+2*(KRWL+1+ex0)+2,vh=gh+2*(KRWL+1.5+ex0),vc=vt2+vh/2,dt=lh+6,
          /* one screen (Ilja 15 Dec 05:40): the values stay where they are; the line between dials and values sits 2.5 px above the figures, so the dials
             get the room the second screen's walls took (up to 1.3 x). 2 px of free space above the ring, inside the top wall. */
          dv=one?vc-gh/2-2.5:vt2-2,db=one?dv:vt2-2,dh=db-dt,
          pt=one?KRWL+2:KRWL+.5+1,pb=one?2:KRWL+.5+2/* Ilja 02:18: 1 px more room above the ring, 2 px below */,sc=ih?Math.max(one?.72:.8,Math.min(one?1.17:1.1,(dh-pt-pb)/ih*(one?.9:1))):1/* Ilja 15 Dec 06:17: 10 % smaller than the first one-screen version (a guess) */,cc=(dt+pt+db-pb)/2+.5;
        if(C.length===R.m.length){g.d={y:+dt.toFixed(2),h:+dh.toFixed(2)};g.v={y:+vt2.toFixed(2),h:+vh.toFixed(2)};if(one){g.one=1;g.d.h=+(vt2+vh-dt).toFixed(2);g.dl=+(dv-dt).toFixed(2)}const set=(k,key,cssv,y)=>{y=+y.toFixed(2);if(k[key]!==y){k[key]=y;k.style.setProperty(cssv,y+(cssv==='--krwS'?'':'px'))}};
          for(const [o,m,c0] of C){set(o.k,'_krwSc','--krwS',sc);set(o.k,'_krwY','--krwY',cc-(c0+sc*(m-c0)))}
          for(const [o,f,tb] of V){set(o.k,'_krwV','--krwV',vc-(f-gh/2)-1/* Ilja 02:27: a pixel higher, room for the ticks */);set(o.k,'_krwTb','--krwTb',tb)}
          for(const [o,f] of L)set(o.k,'_krwL','--krwL',lh-f+1/* Ilja 02:27: a pixel lower, more room under the screens above */)}}
      return g});
    plan.push({p,geo});sig+=geo.map(g=>g.x+','+g.y+','+g.w+','+g.h+'/'+g.m.length+(g.d?'s'+g.d.y+','+g.d.h+','+g.v.y+','+g.v.h+(g.one?'o':''):'')).join(';')+'|'}
  /* the dial grids and the dials too: a grid can reflow (4 to 5 dials a row) without the device changing size (Kick designer, 21:43), and
     a dial that grows (its value font arriving) moves the rows of a spaced-out grid (Hat designer). The observer only fires on a size change. */
  if(KRW.ro)for(const d of [...root.querySelectorAll(':scope>.dev'),...P.keys(),...[].concat(...P.values()).map(o=>o.k)])if(!KRW.seen.has(d)){KRW.seen.add(d);KRW.ro.observe(d)}
  /* write: each row screen lives inside the FIRST dial of its row (that dial is position:relative and makes no stacking context, so the
     screen's z-index -1 still lands behind the whole row). Not as a child of the grid: the device layout counts the grid's children to
     choose its rows (n=kn.children.length), and two extra children gave the Hat designer a third grid row and moved every dial (21:43). */
  const keep=new Set(plan.map(o=>o.p)),host=new Set();for(const o of plan)for(const g of o.geo){host.add(g.m[0].k);g.m[0].k._krwN=1}
  for(const p of root.querySelectorAll('.krwP'))if(!keep.has(p)){p.classList.remove('krwP','krwPs');for(const k of p.querySelectorAll(':scope>.kn')){k.classList.remove('krwF','krwL');for(const l of k.querySelectorAll(':scope>i.krwLp'))l.remove();for(const t of k.querySelectorAll(':scope>span,:scope>output,:scope>svg'))t.style.clipPath='';for(const t of k.querySelectorAll(':scope>i.krwMw'))t.remove();for(const x of ['--krwY','--krwV','--krwL','--krwS'])k.style.removeProperty(x);k._krwY=k._krwV=k._krwL=0;k._krwSc=1;k._krwM=null;k._krwC=null}}
  for(const e of root.querySelectorAll('.krwR'))if(!host.has(e.parentElement))e.remove();
  if(sig===KRW.sig&&[...host].every(k=>k.querySelectorAll(':scope>.krwR').length===k._krwN))return;KRW.sig=sig;
  for(const {p,geo} of plan){p.classList.add('krwP');if(KRW.pos.get(p))p.classList.add('krwPs');
    for(const g of geo){const h=g.m[0].k;let e=h.querySelector(':scope>.krwR');if(!e){e=document.createElement('i');e.className='krwR';e.setAttribute('aria-hidden','true');h.append(e)}
      const s=e.style;s.left=(g.x-g.m[0].x)+'px';s.top=(g.d?g.d.y:g.y-g.m[0].y)+'px'/* split screens are measured in the first dial's own pixels already */;s.width=g.w+'px';s.height=(g.d||g).h+'px';
      /* faint divider lines floating between the dials (Ilja 21:16): not reaching the top or bottom wall; worked out here once per layout */
      let D='';for(let j=1;j<g.m.length;j++){const a=g.m[j-1],b=g.m[j];D+=(D?',':'')+'linear-gradient(transparent,rgba(255,255,255,.075) 30%,rgba(255,255,255,.075) 70%,transparent) '+Math.round((a.x+a.w+b.x)/2-g.x)+'px 50%/1px 80% no-repeat'}
      /* Ilja (15 Dec 06:17): only the vertical lines between the dials, no horizontal one */
      if(D)e.style.setProperty('--krwD',D);else e.style.removeProperty('--krwD')
      g.m.forEach((o,j)=>{o.k.classList.toggle('krwF',j===0);o.k.classList.toggle('krwL',j===g.m.length-1);krwLamp(o.k,e,e,!!g.d)})}}
  try{LSP_HOOKS.refresh()}catch(e){}}
/* the dial's light on the walls, in steps (called by paintCtl for every dial paint) */
/* Ilja (14 Dec 23:36): no glow; each dial is a lamp of the light engine, like a lit screen, and lights the walls of its own row screen. The lamp
   (i.krwLp over the dial's arc, invisible) is laid out with the rest of the light (the #fxin room lists it; it lights only its own .krwR, no pool,
   no grain light). Its light uses the engine's live-lamp hook: the light is laid out once, and the dial's value only turns --lv-krwN C (its colour,
   from transparent at 0 to full at 1) on the room's light layer, in 8 steps and only when the step changes: no light pass while an LFO turns it. */
function krwCs(e){return getComputedStyle(e)}
/* the device's zoom, from its whole width (a dial's offsetHeight is rounded to a whole pixel, which put the wall reflection 0.4 px low) */
function krwZ(k){const d=k.closest('.dev')||k,w=d.offsetWidth;return w?d.getBoundingClientRect().width/w:1}
/* Ilja (14 Dec 23:57): the whole screen gives light, so every lit thing on it is a lamp of its own and the wall shows what is next to it: the
   label's light on the top wall, the value's on the bottom wall, the arc's colour on all of them from further away (the engine mixes them by
   distance). The label and the value are steady, dim, in their own ink; the arc follows the dial's value. */
function krwMk(k,cls,row){let l=k.querySelector(':scope>i.'+cls);if(!l){l=document.createElement('i');l.className='krwLp '+cls;l.setAttribute('aria-hidden','true');k.append(l)}l._krwR=row;return l}
function krwBox(l,x,y,w,h){const s=l.style;s.left=Math.round(x)+'px';s.top=Math.round(y)+'px';s.width=Math.max(4,Math.round(w))+'px';s.height=Math.max(4,Math.round(h))+'px'}
/* a clip that keeps two bands of an element (one along it, the wall, and the element itself), joined by a hair-thin bridge 20 px outside it;
   bands are [from,to] in the element's own pixels, down the element (side 0) or across it (side 1); w is the element's size the other way */
/* the width of the screen's inside wall, the glossy slope that takes the light and the reflections (Ilja 00:44: thinner, more 3D) */
const KRWW=2.5;/* Ilja 15 Dec 05:34: 1 px deeper (was 1.5); the layout keeps 1.5 (KRWL) so the dials keep their room */
const KRWL=1.5;
/* extra room above and below what each split screen shows (Ilja 15 Dec 01:29: the edges sat too close to the dials and the figures) */
const KRWR=4.5;
function krwCut(w,A,B,side){const [a,b]=A[0]<B[0]?[A,B]:[B,A],P=side?[[a[0],-20],[a[1],-20],[a[1],-19.9],[b[0],-19.9],[b[0],-20],[b[1],-20],[b[1],w+20],[a[0],w+20]]
  :[[-20,a[0]],[w+20,a[0]],[w+20,a[1]],[-19.9,a[1]],[-19.9,b[0]],[w+20,b[0]],[w+20,b[1]],[-20,b[1]]];return 'polygon('+P.map(p=>p[0].toFixed(2)+'px '+p[1].toFixed(2)+'px').join(',')+')'}
function krwLamp(k,row,vrow,sp2){if(!k.querySelector(':scope>svg'))return;const sp=k.querySelector(':scope>span'),op=k.querySelector(':scope>output'),W=k.offsetWidth,
   /* exact (sub-pixel) places in the dial's own pixels: offsetTop rounds to whole pixels, which put the reflections a pixel or two below the wall */
   kr=k.getBoundingClientRect(),ks=krwZ(k),yy=e=>{const r=e.getBoundingClientRect();return[(r.top-kr.top)/ks,(r.bottom-kr.top)/ks,(r.left-kr.left)/ks,(r.right-kr.left)/ks]},
   RR=row&&row.isConnected?yy(row):null,RV=vrow&&vrow.isConnected?yy(vrow):RR,two=!!sp2,
   t0=sp?sp.offsetTop+sp.offsetHeight:0,t1=op?op.offsetTop:k.offsetHeight,txt=(e,pw)=>{const w=Math.min(e.offsetWidth,W-4,(e.textContent||'').trim().length*pw+4);return[(W-w)/2,e.offsetTop+2,w,e.offsetHeight-4]};
  /* the arc: the round area between the label and the value; its strength is the dial's value */
  const a=krwMk(k,'krwLa',row);if(!a.dataset.lspLive)a.dataset.lspLive='krw'+(++KRW.n);{const d=Math.max(8,t1-t0-2);krwBox(a,(W-d)/2,(t0+t1-d)/2,d,d)}
  /* split: the label is ink on the panel, outside the screens: no lamp of its own and no reflection */
  if(two&&sp){const l=k.querySelector(':scope>i.krwLt');if(l)l.remove();sp.style.clipPath=''}
  if(!two&&sp&&sp.offsetHeight>5){const l=krwMk(k,'krwLt',row),cs=krwCs(sp);l.dataset.lspPow='.17';l.style.background=cs.color;krwBox(l,...txt(sp,5.4));
   /* and the label mirrors in the top wall (Ilja 00:22): the reflection is cut to the wall's 2 px by a clip, so it never shows inside the screen or past it */
   if(RR){const fs=parseFloat(cs.fontSize)||10,Y=yy(sp),H=Y[1]-Y[0],pt=Math.max(0,(H-fs)/2+fs*.03),d=Math.round(Y[0]-pt-RR[0]-KRWW);
    sp.style.setProperty('--krwRd',d+'px');sp.style.setProperty('--krwRp',pt.toFixed(2)+'px');sp.style.clipPath=krwCut(W,[RR[0]-Y[0],RR[0]-Y[0]+KRWW],[Math.max(pt-.4,RR[0]-Y[0]+KRWW),H+20],0)}}
  if(op&&op.offsetHeight>5){const l=krwMk(k,'krwLo',vrow||row),cs=krwCs(op);l.dataset.lspPow='.22';l.style.background=cs.color;krwBox(l,...txt(op,6.2));
   /* Ilja (15 Dec 00:07, 00:22): the value mirrors faintly in the bottom wall, the glossy plastic 2 px round the screen. A box reflection (painted
      with the text, no layer, no loop) with the glyphs' feet at the wall's top, cut by a clip to exactly the wall (the browser places reflections
      on whole pixels, so the clip, not the mask, sets the edges) */
   /* Ilja (15 Dec 01:01): the reflection is a real one on a sloped wall: the figures mirrored at their feet, squashed (the wall is seen at a
      steep angle), a touch wider (it is nearer), softened by half a pixel and faint. A copy of the value in a 1.5 px window that is the wall
      itself (overflow clip, exact), kept in step by krwHk only when the text changes: no layer, no loop. */
   if(RV){const fs=parseFloat(cs.fontSize)||10,Y=yy(op),H=Y[1]-Y[0],feet=Y[1]-((H-fs)/2+fs*.2),wt=RV[1]-KRWW;op.style.clipPath='';
    let w=k.querySelector(':scope>i.krwMw');if(!w){w=document.createElement('i');w.className='krwMw';w.setAttribute('aria-hidden','true');w.innerHTML='<b></b>';k.append(w)}
    const m=w.firstChild,ocs=krwCs(op),L=Y[2]-8,ws=w.style,ms=m.style;ws.left=L.toFixed(2)+'px';ws.top=wt.toFixed(2)+'px';ws.width=(Y[3]-Y[2]+16).toFixed(2)+'px';ws.height=KRWW+'px';
    ms.left='8px';ms.top=(Y[0]-wt).toFixed(2)+'px';ms.width=(Y[3]-Y[2]).toFixed(2)+'px';ms.height=H.toFixed(2)+'px';ms.font=ocs.font;ms.letterSpacing=ocs.letterSpacing;ms.color=ocs.color;ms.textAlign=ocs.textAlign;
    ms.transformOrigin='50% '+(feet-Y[0]).toFixed(2)+'px';ms.transform='translateY('+(wt-feet+.2).toFixed(2)+'px) scale(1.05,-.55)';
    k._krwM=m;k._krwO=op;m._h=null;krwMirror(k)}}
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
  lay.style.setProperty('--lv-'+l.dataset.lspLive+'C','color-mix(in srgb,'+k._krwC+' '+Math.round(96*v*v)+'%,transparent)')}
function krwMirror(k){const m=k._krwM,o=k._krwO;if(!m||!o)return;const h=o.innerHTML;if(m._h!==h){m._h=h;m.innerHTML=h}}
function krwHk(el,n,C){if(el._krwM)krwMirror(el);const a=C&&C.spec&&C.spec.bi?Math.abs(n-.5)*2:n,s=Math.round(Math.max(0,Math.min(1,a))*KRW.steps);if(el._krw===s)return;el._krw=s;if(el._krwC)krwLv(el)}
window.krwHk=krwHk;window.KRW_HOOKS={scan:krwScan,soon:krwSoon,off(v){KRW.off=!!v;KRW.sig='';krwScan()},state:()=>({sig:KRW.sig,rows:document.querySelectorAll('#fxin .krwR').length})};
{const _rf=renderFx;renderFx=function(){const r=_rf.apply(this,arguments);krwSoon();return r}}
{const st=document.createElement('style');st.id='krwCss';const W='html body:not(.krwOff) #fxin',C='color-mix(in srgb,var(--c,#ff9d2e) ';
 st.textContent=W+' .krwP{isolation:isolate}'+W+' .krwP.krwPs{position:relative}'+
  /* the row screen: the track pan screen's floor, lip and walls */
  W+' .krwR{position:absolute;z-index:-2;pointer-events:none;border-radius:3px;background:var(--krwD,none),#15171d;box-shadow:0 -.5px 0 rgba(0,0,0,.5),0 .75px 0 rgba(255,255,255,.012)}'+
  'html body #fxin .lspL i.krwH{opacity:.5!important}'+/* Ilja 00:44: the light on the screen wall is see-through, the wall shows under it */
  W+' .krwR::after{content:"";position:absolute;inset:0;border-radius:inherit;pointer-events:none;'+
   /* 19:24 Ilja's picks from the effects page: glass edge (a hair-thin lit line inside the bottom wall, a faint sheen under the top wall), the vignette,
     wall shade (each wall shades the screen a little further in) and picture under the glass (the top wall's shadow reaches further down). All fixed: drawn once. */
   'background:linear-gradient(to bottom,transparent 1px,rgba(255,255,255,.03) 1.5px,transparent 6px),radial-gradient(ellipse 75% 90% at 50% 46%,transparent 55%,rgba(0,0,0,.07) 80%,rgba(0,0,0,.15) 100%),'+
   /* wall shade + picture under the glass as plain gradients (not blurred shadows: a moving dial re-rasters what lies under it, and gradients are far cheaper) */
   'linear-gradient(to bottom,rgba(0,0,0,.3) 0,rgba(0,0,0,.14) 4px,rgba(0,0,0,.05) 8px,transparent 13px),linear-gradient(to top,rgba(0,0,0,.14) 0,rgba(0,0,0,.05) 3px,transparent 7px),'+
   'linear-gradient(to right,rgba(0,0,0,.16) 0,rgba(0,0,0,.05) 3px,transparent 8px),linear-gradient(to left,rgba(0,0,0,.16) 0,rgba(0,0,0,.05) 3px,transparent 8px);'+
   /* Ilja (15 Dec 00:22, 00:44): the screen's inside edge is a 1.5 px slope of glossy plastic all round, lit from above like a real recess: the top wall
     faces down and lies in shade, the bottom wall faces up and catches the room light, the sides between. Each wall is shaded across its width (lighter
     at the rim, darker where it meets the glass), with a hair-thin specular lip on the bottom rim and a dark crease at the foot, so it reads as an
     edge with depth, not a flat line. The light and the reflections lie on it. Plain box-shadows: drawn once */
   'box-shadow:inset 0 -.5px 0 0 rgba(255,255,255,.018),inset 0 -.9px 0 0 rgba(255,255,255,.008),inset 0 -2.5px 0 0 rgba(255,255,255,.009),'/* Ilja 01:40: the lit bottom wall 80 % fainter (from afar it read as a white line) */+
   'inset 0 .6px 0 0 rgba(0,0,0,.22),inset 0 1.5px 0 0 rgba(0,0,0,.3),inset .6px 0 0 0 rgba(255,255,255,.02),inset -.6px 0 0 0 rgba(255,255,255,.02),'+
   'inset 1.5px 0 0 0 rgba(255,255,255,.018),inset -1.5px 0 0 0 rgba(255,255,255,.018),inset 0 0 0 3px rgba(0,0,0,.32),inset 0 4px 3px -1.5px rgba(0,0,0,.55),inset 0 7px 5px -4px rgba(0,0,0,.3),inset 2.5px 0 2px -1px rgba(0,0,0,.4),inset -2.5px 0 2px -1px rgba(0,0,0,.4)}'+
  /* inside a row the dial is drawn straight on the screen: no round well of its own */
  W+' .dev .kn>svg{background:none!important;box-shadow:none!important}'+W+' .krwP>.kn{position:relative}'+
  /* the dial's lamp: laid out by the light engine, never seen itself */
  W+' .krwP>.kn>i.krwMw{position:absolute;overflow:hidden;pointer-events:none;z-index:0}'+W+' .krwP>.kn>i.krwMw>b{position:absolute;white-space:nowrap;font-weight:inherit;opacity:.17;filter:blur(.5px)}'+
  W+' .krwP>.kn>svg[data-krw-s=left]{-webkit-box-reflect:left var(--krwSd,0px) linear-gradient(to right,rgba(0,0,0,.22),rgba(0,0,0,.22) 2px,rgba(0,0,0,.06) 6px,transparent 6px)}'+
  W+' .krwP>.kn>svg[data-krw-s=right]{-webkit-box-reflect:right var(--krwSd,0px) linear-gradient(to left,rgba(0,0,0,.22),rgba(0,0,0,.22) 2px,rgba(0,0,0,.06) 6px,transparent 6px)}'+
  /* split (Ilja 00:47): the value steps down so both screens have room round what they show and a strip of panel between them; the label is printed ink */
  W+' .krwP>.kn.krw2>output{margin-top:2px;transform:translateY(var(--krwV,0px))}'+W+' .krwP>.kn.krw2>svg{transform:translateY(var(--krwY,0px)) scale(var(--krwS,1))}'+W+' .krwP>.kn.krw2>span{transform:translateY(var(--krwL,0px))}'+W+' .krwP>.kn>span.krwLs{font-size:85%!important}'+W+' .krwP>.kn>span.krwL2{font-size:72%!important}'+W+' .krwP>.kn.krw2>span{-webkit-box-reflect:none!important}'+
  W+' .krwP>.kn:not(.krw2)>span{-webkit-box-reflect:above var(--krwRd,0px) linear-gradient(rgba(0,0,0,.32),rgba(0,0,0,.32) var(--krwRp,4px),rgba(0,0,0,.08) calc(var(--krwRp,4px) + 4px),transparent calc(var(--krwRp,4px) + 4px))}'+
  W+' .krwP>.kn>i.krwLp{position:absolute;pointer-events:none;border-radius:3px;background:var(--c,#ff9d2e);opacity:0}'+W+' .krwP>.kn>i.krwLa{border-radius:50%}'+
  /* Lightest: plain flat squares */
  'html body.fxmin:not(.krwOff) #fxin .krwR{box-shadow:none;background:#15171d}html body.fxmin:not(.krwOff) #fxin .krwR::after{display:none}html body.fxmin #fxin .krwP>.kn>output,html body.fxmin #fxin .krwP>.kn>span,html body.fxmin #fxin .krwP>.kn>svg{-webkit-box-reflect:none}html body.fxmin #fxin .krwP>.kn>i.krwMw{display:none}'+
  'html body.krwOff #fxin .krwR{display:none}';
 document.head.appendChild(st)}
/* Ilja (15 Dec 02:01): no tooltips on the device dials. While a dial turns, its value moves up a little smaller in its own value screen and the change
   (+196 Hz) pops up under it in a very small font, with the Mixer button hover bounce (cubic-bezier(.2,1.5,.32,1), 220 ms). Classes are written once at
   the start and once at the end of a turn; the change text only when it changes (from krwHk, the dial paint). Other controls keep the old badge. */
function krwTurnOn(){try{return krwOn()&&(typeof scxOn!=='function'||scxOn())}catch(e){return false}}
function krwTurnP(C){let t='';try{t=String(C.spec.f(C.get()))}catch(e){return null}const m=[...t.replace(/ | /g,' ').matchAll(/([−\-+]?)(\d*\.?\d+)\s*(kHz|Hz|ms|s|dB|st|ct|%|×|x)?/g)].pop();if(!m)return null;let v=parseFloat(m[2])*(m[1]==='−'||m[1]==='-'?-1:1),u=m[3]||'';const dec=(m[2].split('.')[1]||'').length;if(u==='kHz'){v*=1000;u='Hz'}return{v,u,dec}}
function krwTurnTx(k,C){if(!k._krwDl)return;let t='';try{const a0=k._krwA0,a1=C&&krwTurnP(C);if(a0&&a1&&a1.u===a0.u){const d=a1.v-a0.v,q=Math.abs(d),sg=q<Math.pow(10,-a1.dec)/2?'±':d<0?'−':'+';
  /* Ilja 02:27: no unit at all (+1.6, +45) */t=a1.u==='Hz'?sg+(q>=1000?(q/1000).toFixed(q>=10000?0:1):Math.round(q)):sg+q.toFixed(Math.min(2,a1.dec))}}catch(e){}if(k._krwDl._t!==t){k._krwDl._t=t;k._krwDl.textContent=t}}
function krwTurnStart(k){const sv=k.querySelector(':scope>svg');if(!sv)return;KRW.turn=k;let d=k._krwDl;if(!d){d=document.createElement('i');d.className='krwDl';d.setAttribute('aria-hidden','true');k.appendChild(d);k._krwDl=d}
  /* the ring ink box, in the dial own pixels: the change sits in the gap at the bottom of the ring, under the pointer */
  const z=krwZ(k),K=k.getBoundingClientRect();let t=1e9,b=-1e9,l=1e9,r=-1e9;for(const e of sv.children){const q=e.getBoundingClientRect();if(!q.height&&!q.width)continue;t=Math.min(t,q.top);b=Math.max(b,q.bottom);l=Math.min(l,q.left);r=Math.max(r,q.right)}
  if(b>t){const cy=(t+b)/2,rr=(b-t)/2;k.style.setProperty('--krwDT',((cy+.8*rr-K.top)/z).toFixed(1)+'px');k.style.setProperty('--krwDF',Math.max(5,Math.min(7.8,rr/z*.51)).toFixed(1)+'px');k.style.setProperty('--krwDX',(((l+r)/2-K.left)/z).toFixed(1)+'px')}
  /* the value keeps its width while it turns, so C2 32 Hz and F2 44 Hz do not shift */
  const o=k.querySelector(':scope>output');if(o)o.style.minWidth=(o.getBoundingClientRect().width/z).toFixed(1)+'px';
  try{k._krwA0=cd&&cd.C&&KRW.g0!=null?(()=>{const C=cd.C,g=C.get;C.get=()=>KRW.g0;try{return krwTurnP(C)}finally{C.get=g}})():null;krwTurnTx(k,cd&&cd.C)}catch(e){}document.body.classList.add('krwTurn');void d.offsetWidth;k.classList.add('krwTn')}
function krwTurnEnd(){const k=KRW.turn;KRW.turn=null;document.body.classList.remove('krwTurn');if(k){k.classList.remove('krwTn');const o=k.querySelector(':scope>output');if(o)o.style.minWidth=''}}
document.addEventListener('pointermove',()=>{if(KRW.turn)return;try{if(!cd||!cd.pushed||!cd.el||!krwTurnOn())return;const k=cd.el.closest&&cd.el.closest('#fxin .kn.krw2');if(k)krwTurnStart(k)}catch(e){}});
document.addEventListener('pointerdown',()=>{try{KRW.g0=cd&&cd.C?cd.C.get():null}catch(e){KRW.g0=null}},true);document.addEventListener('pointerup',krwTurnEnd);document.addEventListener('pointercancel',krwTurnEnd);addEventListener('blur',krwTurnEnd);
{const _h=krwHk;krwHk=function(el,n,C){_h(el,n,C);if(el===KRW.turn)krwTurnTx(el,C)};window.krwHk=krwHk}
{const st=document.createElement('style');st.id='krwTurnCss';const W='html body:not(.krwOff) #fxin .krwP>.kn.krw2',E='cubic-bezier(.2,1.5,.32,1)';
 st.textContent='html body.krwTurn #scxChip,html body.krwTurn #scxTick,html body.krwTurn #lfScxD,html body.krwTurn #lfScxL{display:none!important}'+
  /* the value never turns red and keeps its digits the same width */
  W+'.act>output{color:var(--krwOc,inherit)}'+W+'>output{font-variant-numeric:tabular-nums}'+
  W+'>i.krwDl{position:absolute;left:var(--krwDX,50%);top:var(--krwDT,0px);height:1.3em;margin:-.65em 0 0;font:700 var(--krwDF,7px)/1.3 var(--ffu,Inter,system-ui,sans-serif);font-variant-numeric:tabular-nums;'+
   'text-align:center;white-space:nowrap;color:rgba(240,242,248,.85);pointer-events:none;opacity:0;transform:translate(-50%,3px) scale(.7);transition:transform 220ms '+E+',opacity 120ms linear;z-index:1}'+
  W+'.krwTn>i.krwDl{opacity:1;transform:translate(-50%,0) scale(1)}'+
  'html body.fxmin #fxin .kn.krw2>i.krwDl{transition:none}@media (prefers-reduced-motion:reduce){'+W+'>i.krwDl{transition:none}}';
 document.head.appendChild(st)}
/* Ilja (15 Dec 02:20): the scrolling ticks of the transport clocks, under each dial value: they scroll when the dial moves, with the clock
   ticks' own physics (lfTk: the distance still to go eased by .22 a frame, at most 3 px a frame, at most 36 px behind). The strip is the
   value's ::after and the reflection's copy has the same strip (b::after), so the ticks show in the bottom wall with the value. The offset
   is written on those two elements only (no inherited variable on the dial), and only while a strip still moves: nothing runs at rest. */
const KRWT={on:new Set(),q:0,K:240};
function krwTkStep(){KRWT.q=0;for(const k of KRWT.on){let p=k._krwTp||0;const st=Math.abs(p)<.05?p:Math.max(-3,Math.min(3,p*.22));p-=st;k._krwTp=p;k._krwTx=((k._krwTx||0)+st)%20;
    const v=(-(((k._krwTx%20)+20)%20)).toFixed(2)+'px';if(k._krwTv!==v){k._krwTv=v;const o=k._krwO||k.querySelector(':scope>output');if(o)o.style.setProperty('--krwTx',v);const b=k._krwM&&k._krwM.firstElementChild;if(b)b.style.setProperty('--krwTx',v)}
    if(!p)KRWT.on.delete(k)}
  if(KRWT.on.size&&!KRWT.q){KRWT.q=1;(window.pcuFirst||requestAnimationFrame)(krwTkStep)}}
function krwTk(k,n){if(!k.classList.contains('krw2')||!isFinite(n))return;const tg=n*KRWT.K;if(k._krwTg==null||k!==KRW.turn){k._krwTg=tg;return}/* Ilja 02:50: only the dial being turned scrolls; LFOs and automation cost nothing */if(tg===k._krwTg)return;
  k._krwTp=Math.max(-36,Math.min(36,(k._krwTp||0)+tg-k._krwTg));k._krwTg=tg;KRWT.on.add(k);if(!KRWT.q){KRWT.q=1;(window.pcuFirst||requestAnimationFrame)(krwTkStep)}}
{const _h=krwHk;krwHk=function(el,n,C){_h(el,n,C);try{krwTk(el,n)}catch(e){}};window.krwHk=krwHk}
{const st=document.createElement('style');st.id='krwTkCss';const W='html body:not(.krwOff) #fxin .krwP>.kn.krw2',
  T='background:linear-gradient(90deg,rgba(255,255,255,.46) 0 1.2px,transparent 1.2px) var(--krwTx,0px) 100%/16px 2.4px repeat-x,linear-gradient(90deg,rgba(255,255,255,.24) 0 1.2px,transparent 1.2px) var(--krwTx,0px) 100%/4px 1.2px repeat-x;'+
    '-webkit-mask:linear-gradient(90deg,transparent,#000 22%,#000 78%,transparent);mask:linear-gradient(90deg,transparent,#000 22%,#000 78%,transparent)';
 st.textContent=W+'>output::after{content:"";position:absolute;left:50%;width:52px;margin-left:-26px;bottom:calc(var(--krwTb,2px) - 4px);height:2.4px;pointer-events:none;'+T+'}'+
  W+'>i.krwMw>b::after{content:"";position:absolute;left:50%;width:52px;margin-left:-26px;bottom:calc(var(--krwTb,2px) - 4px);height:2.4px;'+T+'}'+
  W+'>output::after,'+W+'>i.krwMw>b::after{opacity:0;transition:opacity 160ms linear}'+W+'.krwTn>output::after,'+W+'.krwTn>i.krwMw>b::after{opacity:1}'+'html body.fxmin #fxin .kn.krw2.krwTn>output::after{opacity:.7}';
 document.head.appendChild(st)}
/* ===== end task KRW ===== */
