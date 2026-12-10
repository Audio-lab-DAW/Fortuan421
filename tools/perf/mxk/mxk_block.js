/* ===== task MXK (Ilja, 10 Dec 2026): Mixer drawing and the zoom stalls, from the 1.033 report + trace (28 fps, Mixer open, playing).
   Inserted by tools/perf/mxk/mxk_edit.py. Same look, same behaviour; each part has a switch (UI.<name>=false = as before, at once):
   1  UI.mxkDw  Chromium brings the page's styles up to date on every canvas ctx.font write. drawMixer wrote styles (setProperty: level
                wells, bars, read-outs) between its canvas text, so each font write after a style write was a full style pass: in the trace
                45 % of drawMixer was 'set font' (82 ms a second of forced style). Its style writes are now queued and done in one go when
                drawMixer ends (same frame, same values). Headless with the Stereo strip pictures: font time in drawMixer 4.2-4.8 -> 0.2 ms a frame.
   2  UI.mxkHp  a meter seen for the first time is not measured at once (clientHeight between two meter writes = one forced layout per
                meter: 80-110 ms after every header rebuild); its ResizeObserver gives the height before the next frame, the first frame
                uses the unrounded level (one frame, the same picture).
   3  UI.mxkHo  when zooming crosses the compact track size, the headers are rebuilt for the Compact layout; the Mixer was rebuilt with
                them (renderHeaders calls renderMixer) although nothing in it changed: 100+ ms of the 380-540 ms stalls.
   4  UI.mxkHm  header meter heights (hmfAll): all reads first, then all writes (was read, write, read ... = a layout per track).
   5  UI.mxkOrd drawMixer runs at the start of the frame, before the arrangement, the clock texts and the arrangement's shift are written
                (the same idea as the devices' UI.pfxOrd): its first font write then no longer pays for the frame's other style changes.
   Counters: MXK (dq queued writes, ho header-only rebuilds). A font write cache was tried and dropped: the fonts alternate, it skipped almost none. ===== */
const MXK={dq:0,ho:0,q:null,hoOn:0,ef:-1};
function mxkOn(k){return!(typeof UI!=='undefined'&&UI&&UI[k]===false)}
/* 1: drawMixer's style writes in one go at its end */
{const SP=CSSStyleDeclaration.prototype,nsp=SP.setProperty;
 function mxkFlush(){const q=MXK.q;MXK.q=null;if(!q)return;for(let i=0;i<q.length;i+=4){try{nsp.call(q[i],q[i+1],q[i+2],q[i+3])}catch(e){}}}
 SP.setProperty=function(k,v,p){const q=MXK.q;if(q){q.push(this,k,v,p===undefined?'':p);MXK.dq++;return}return nsp.apply(this,arguments)};
 const _d=drawMixer;drawMixer=function(){if(MXK.q||!mxkOn('mxkDw'))return _d.apply(this,arguments);MXK.q=[];try{return _d.apply(this,arguments)}finally{mxkFlush()}};
 try{Object.defineProperty(drawMixer,'name',{value:'drawMixer'})}catch(e){}
 window.MXK_FLUSH=mxkFlush}
/* 2: first sight of a meter without a forced layout */
{const _p=pm3dH;pm3dH=function(el){if(el._pm3dO===1||!PM3D.ro||!mxkOn('mxkHp'))return _p(el);el._pm3dO=1;PM3D.r++;PM3D.ro.observe(el);return el._hp}}
/* 3: header-only rebuild (the compact size switch) keeps the Mixer as it is */
{const _r=renderMixer;renderMixer=function(){if(MXK.hoOn&&mxkOn('mxkHo')){const w=document.getElementById('mixWin');if(w&&w.querySelector('.mx[data-id]')){MXK.ho++;return}}return _r.apply(this,arguments)};
 try{Object.defineProperty(renderMixer,'name',{value:'renderMixer'})}catch(e){}}
function mxkHdrOnly(fn){MXK.hoOn++;try{return fn()}finally{MXK.hoOn--}}
/* 4: header meter heights, reads then writes */
{const _h=hmfAll;hmfAll=function(){if(!mxkOn('mxkHm')||typeof hdrin==='undefined'||!hdrin)return _h.apply(this,arguments);
 if(!HMF.ro&&typeof ResizeObserver==='function')HMF.ro=new ResizeObserver(es=>{for(const e of es)try{hmfZw(e.target)}catch(x){}});
 const W=[];for(const vm of hdrin.querySelectorAll('.hdr .zw>.vm')){const zw=vm.parentElement;if(HMF.ro&&!zw._hmf){zw._hmf=1;HMF.ro.observe(zw)}
  const on=UI.hmf!==false&&zw.classList.contains('zw')&&!!vm.style.gridRow;W.push(vm,on?Math.max(8,zw.clientHeight-vm.offsetTop)+'px':null)}
 for(let i=0;i<W.length;i+=2){const vm=W[i],v=W[i+1];if(v==null){if(vm.style.maxHeight)vm.style.removeProperty('max-height')}else if(vm.style.maxHeight!==v){vm.style.setProperty('max-height',v,'important');HMF.n++}}}}
/* 5: drawMixer first in the frame (frame0 asks early(); the old call asks done()) */
function mxkEarly(){if(!mxkOn('mxkOrd'))return false;MXK.ef=FRN;return true}
function mxkDone(){return MXK.ef===FRN}
window.MXK_HOOKS={st:MXK,hdrOnly:mxkHdrOnly,early:mxkEarly,done:mxkDone};
/* ===== end task MXK ===== */
