/* ===== task MCF (Ilja, 16 Dec 2026 21:09): a thinner (or wider) Mixer channel fits everything inside it =====
   Ilja: "if you make a channel smaller in width, it should also make the stereoscope or anything else smaller and thinner to make it fit".
   Found: the channel picture took one size for the whole Mixer (--msq, measured on the first channel, which is a group channel since the
   folder tabs), so it spilled into the next channel when a channel was dragged thin; the fader block (62 px with its dB scale) and the
   M / S / record row (22 px each at least) did not shrink either.
   - Each channel is a size container (CSS only, nothing measured per frame): below 62 px of room the dB scale steps aside and the fader
     and meters move to the middle; below 72 px the three buttons share the width. The picture is never wider than its channel.
   - A channel made wider than the normal width shows its picture across its whole width.
   - The picture size of the normal channels is measured on a channel of normal width (not a group channel or a resized one).
   - A group channel follows the drag too (its fixed 80 px class is dropped while it has its own width).
   - Works the same while dragging: the shared picture canvas (MXC), the GPU meter canvas and the group box read their places each drag
     frame already (task MCW). No loop, no timer, no observer. Off: UI.mcfX=false. Hook: MCF_HOOKS.state(). */
const MCF={n:{mark:0}};
const mcfOn=()=>typeof UI!=='object'||UI.mcfX!==false;
{const st=document.createElement('style');st.id='mcfCss';st.textContent=
 'body:not(.mcfOff) #mixWin:not(.mxcmp) .mxs>.mx:not(.master){container:mcf/inline-size}'+
 'body:not(.mcfOff) #mixWin:not(.mxcmp) .mxs>.mx:not(.master) .mxv{max-width:100%!important}'+
 'body:not(.mcfOff) #mixWin:not(.mxcmp) .mxs>.mx.mcfW:not(.master) .mxv{width:100%!important}'+
 '@container mcf (max-width:61.5px){'+
  'body:not(.mcfOff) #mixWin:not(.mxcmp) .mx .mxf .fsc{display:none!important}'+
  'body:not(.mcfOff) #mixWin:not(.mxcmp) .mx .mxf .fwrap{width:44px!important}'+
  'body:not(.mcfOff) #mixWin:not(.mxcmp) .mx .mxf .fwrap>.fm,body:not(.mcfOff) #mixWin:not(.mxcmp) .mx .mxf .fwrap>.fv{translate:-19px 0}}'+
 '@container mcf (max-width:71.5px){'+
  'body:not(.mcfOff) #mixWin:not(.mxcmp) .mx .mxb{gap:2px}'+
  'body:not(.mcfOff) #mixWin:not(.mxcmp) .mx .mxb button{min-width:0!important;padding-left:0!important;padding-right:0!important;flex:1 1 0!important}}';
 document.head.appendChild(st)}
/* the normal channel that sizes every picture: a channel of normal width (not a group channel, not resized); null = the old first channel */
function mcfRef(ms){if(!mcfOn()||!ms)return null;for(const mx of ms.querySelectorAll(':scope>.mx[data-id]:not(.master):not(.mfbN)')){const t=S.tracks.find(x=>x.id===mx.dataset.id);if(t&&t.kind!=='group'&&!(typeof mcwW==='function'&&mcwW(t)))return mx}return null}
/* wider than normal: the picture spans the channel (one class per channel, set on build, on release and on the dragged channel only) */
function mcfWide(mx,w,def){const on=mcfOn()&&UI.msqFull!==false&&w>def+1;if(mx.classList.contains('mcfW')!==on){mx.classList.toggle('mcfW',on);MCF.n.mark++}}
function mcfMark(){const w=document.getElementById('mixWin');if(!w||w.hidden)return;document.body.classList.toggle('mcfOff',!mcfOn());const ms=w.querySelector('.mxs');if(!ms)return;const def=mcwDef();
  for(const mx of ms.querySelectorAll(':scope>.mx[data-id]:not(.master)')){const t=S.tracks.find(x=>x.id===mx.dataset.id);mcfWide(mx,(t&&mcwW(t))||def,def)}}
{const _r=renderMixer;renderMixer=function(){const r=_r.apply(this,arguments);try{mcfMark()}catch(e){console.error('task MCF',e)}return r}}
{const _l=mcwRelayout;mcwRelayout=function(){try{const d=MCW.d;if(d){mcfWide(d.mx,d.cur,mcwDef())}}catch(e){}return _l.apply(this,arguments)}}
{const _s=mcwStart;mcwStart=function(){const r=_s.apply(this,arguments);try{if(MCW.d&&mcfOn())MCW.d.mx.classList.remove('mfbN')}catch(e){}return r}}
function mcfAfter(){try{mcfMark();if(typeof mfbSync==='function')mfbSync();mcwRelayout()}catch(e){console.error('task MCF',e)}}
{const _e=mcwEnd;mcwEnd=function(){const had=!!MCW.d,r=_e.apply(this,arguments);if(had)mcfAfter();return r}}
{const _t=mcwSet;mcwSet=function(){const r=_t.apply(this,arguments);if(r)mcfAfter();return r};if(window.MCW_HOOKS)MCW_HOOKS.set=mcwSet}
/* Ilja 21:17: the stereo picture shows only whole rows. Its height snaps: the square alone, then with Phase, then Balance, then Width;
   from there on the phase history grows with the room. No empty black box under the scope. (Row ends from the stereo drawing:
   Phase bar ticks end 25 px under the square, Balance 49, Width's number 76, the history starts at 83 and needs 21 px.) */
const MCF_ROWS=[78,52,28,0];
function mcfSnap(H,S0){if(!mcfOn())return H;if(H>=S0+104)return H;for(const r of MCF_ROWS)if(H>=S0+r)return S0+r;return H}
{const _q=msqFit;msqFit=function(w){const r=_q.apply(this,arguments);try{if(mcfOn()&&w){const S=parseFloat(w.style.getPropertyValue('--msq')),h=parseFloat(w.style.getPropertyValue('--msqh'));
  if(S>0)MCF.msq=S;if(S>0&&h>0){const n=Math.floor(mcfSnap(h,S));if(n!==h)w.style.setProperty('--msqh',n+'px')}}}catch(e){console.error('task MCF snap',e)}return r}}
/* Ilja 21:18: pictures flickered while scrolling the Mixer sideways. The shared picture canvas was wiped on every scroll event and each
   picture came back only when it was drawn again (quiet channels, channels just scrolled in and the pan screens later than the next frame).
   Now the canvas content slides with the scroll (one copy of the canvas onto itself; a pinned Master keeps its place), and the pictures
   then draw at their new places as before. Never a wipe on scroll any more (with the app zoomed a scroll step can be part of a pixel: whole pixels slide, the rest is caught by a re-measure that keeps the pixels too). */
function mcfScroll(ms){const c=MXC.cv,g=MXC.g;if(!c||!g)return false;const s=ms.scrollLeft,ps=MXC.psl==null?MXC.sl:MXC.psl;MXC.psl=s;if(!mcfOn())return false;
  const d=(ps-s)*MXC.ks+(MXC.err||0),dx=Math.round(d);MXC.err=d-dx;if(Math.abs(dx)>=c.width){MXC.err=0;mxcGeo();return true}
  let lim=c.width;const M=ms.querySelector('.mx.master canvas.mxv'),R=M&&MXC.r.get(M);if(R&&R.pin){const a=M.closest('.mx').getBoundingClientRect(),mr=ms.getBoundingClientRect();lim=Math.max(0,Math.floor((a.left-(mr.left+ms.clientLeft*MXC.ks/MXC.k))*MXC.k))}
  g.save();g.setTransform(1,0,0,1,0,0);g.beginPath();g.rect(0,0,lim,c.height);g.clip();g.globalCompositeOperation='copy';if(dx)g.drawImage(c,dx,0);g.restore();MCF.n.slide=(MCF.n.slide|0)+1;
  /* zoomed app: a scroll step can be a part of a device pixel; the slide keeps whole pixels and re-measures once the rest passes 3/4 px */
  if(Math.abs(MXC.err)>.75){MXC.err=0;mxcGeo()}return true}
/* Ilja 21:22: resizing a channel hid every picture until it was drawn again. mxcGeo wipes the shared canvas when it measures (each drag
   frame, window resize, Mixer fit). Now the old pixels of every picture are first copied aside (one canvas copy) and put back at the
   picture's new place and size, so a picture is never blank; the live drawing then takes over as before. */
function mcfOld(){const c=MXC.cv,ms=MXC.ms;if(!MXC.ok||!c||!ms||c.width<2||!mcfOn())return null;const Z=ZOOM||1,k=MXC.k,dx=(MXC.sl-ms.scrollLeft)*MXC.ks,L=[];
  const add=(cv,ssc)=>{const R=MXC.r.get(cv);if(!R)return;L.push([cv,R.x+(R.pin?0:dx),R.y,ssc?R.dw:R.w*Z*k,ssc?R.dh:R.h*Z*k])};
  for(const cv of (typeof MXV!=='undefined'&&MXV)||[])if(cv.isConnected)add(cv,0);for(const sc of ms.querySelectorAll('.mxp[data-k="hp"] canvas.ssec'))add(sc,1);
  if(!L.length)return null;let s=MCF.sc;if(!s){s=MCF.sc=document.createElement('canvas');MCF.sg=s.getContext('2d')}
  if(s.width!==c.width||s.height!==c.height){s.width=c.width;s.height=c.height}else MCF.sg.clearRect(0,0,s.width,s.height);MCF.sg.drawImage(c,0,0);return L}
function mcfPut(L){if(!L||!MXC.ok||!MXC.g)return;const g=MXC.g,s=MCF.sc,Z=ZOOM||1,k=MXC.k;g.save();g.setTransform(1,0,0,1,0,0);g.imageSmoothingEnabled=true;
  for(const[cv,x,y,w,h] of L){const R=MXC.r.get(cv);if(!R||w<1||h<1)continue;const ssc=cv.classList.contains('ssec'),nw=ssc?R.dw:R.w*Z*k,nh=ssc?R.dh:R.h*Z*k;
    const sx=Math.max(0,x),sy=Math.max(0,y),ex=Math.min(s.width,x+w),ey=Math.min(s.height,y+h);if(ex-sx<1||ey-sy<1)continue;const fx=nw/w,fy=nh/h;
    g.drawImage(s,sx,sy,ex-sx,ey-sy,R.x+(sx-x)*fx,R.y+(sy-y)*fy,(ex-sx)*fx,(ey-sy)*fy)}g.restore();MCF.n.keep=(MCF.n.keep|0)+1}
/* MTC fix 6 defers the real measure to the next frame's read phase (or the first picture drawn), so the old pixels are kept from the
   first call until the measure really ran; during a channel drag the measure runs at once (the drag frame needs the new places). */
const mcfDefer=()=>typeof MTC==='object'&&MTC&&typeof MTC.on==='function'&&MTC.on('Mxc')&&typeof MTC.mxcFlush==='function';
function mcfSettle(){const L=MCF.pend;if(!L)return;MCF.pend=null;try{if(mcfDefer())MTC.mxcFlush();MXC.psl=null;MXC.err=0;mcfPut(L)}catch(e){console.error('task MCF keep',e)}}
{const _g=mxcGeo;mxcGeo=function(){if(!MCF.pend){try{MCF.pend=mcfOld()}catch(e){}}const r=_g.apply(this,arguments);
  if(!mcfDefer()||(typeof MCW==='object'&&MCW.d)||(typeof MFBG==='object'&&MFBG.d))mcfSettle();else if(!MCF.pend){MXC.psl=null;MXC.err=0}else if(!MCF.ps){MCF.ps=1;(window.pcuPre||requestAnimationFrame)(()=>{MCF.ps=0;mcfSettle()})}return r}}
{const _G=mxcG;mxcG=function(){if(MCF.pend)mcfSettle();return _G.apply(this,arguments)}}
{const _S=mxcSse;mxcSse=function(){if(MCF.pend)mcfSettle();return _S.apply(this,arguments)}}
/* Ilja 21:26: a wide channel shows a bigger stereo scope: when the rows would not fit under a full-width square, the square takes the height that leaves the
   Phase, Balance and Width rows whole, as long as that square is still at least the size of a normal channel's; else the scope fills the height. */
function mcfSq(W,H){const b=Math.min(W,H);if(!mcfOn()||H-b>=78)return b;const k=Math.floor(Math.min(W,H-78));return k>=(MCF.msq||64)?k:b}
/* a whole group resized by its outer edge (task MFB5): the same wide marks, per frame on the dragged channels and once on release */
if(typeof mfbGFrame==='function'){const _f=mfbGFrame;mfbGFrame=function(){const d=MFBG.d,r=_f.apply(this,arguments);try{if(d){const def=mcwDef();for(const s of d.S)mcfWide(s.mx,s.cur,def)}}catch(e){}return r}}
if(typeof mfbGEnd==='function'){const _g=mfbGEnd;mfbGEnd=function(){const had=!!MFBG.d,r=_g.apply(this,arguments);if(had)mcfAfter();return r}}
window.MCF_HOOKS={state:()=>({on:mcfOn(),ref:(()=>{const m=mcfRef(document.querySelector('#mixWin .mxs'));return m&&m.dataset.id})(),wide:[...document.querySelectorAll('#mixWin .mx.mcfW')].map(m=>m.dataset.id),n:Object.assign({},MCF.n)})};
/* ===== end of task MCF ===== */
