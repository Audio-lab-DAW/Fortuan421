/* ===== task MGW (14 Dec 2026, benchmark brief OPUS 2: the page grew ~300 MB a look in one tab, Ilja's Mac mini ran out of memory).
   Cause (measured headless, tools/edits/mgw/mgw_offline_test.py): Chromium never frees an OfflineAudioContext once its AudioWorklet has
   loaded a module, even after the render finished and nothing points to it (a worklet global scope with all our DSP code stays alive with it,
   10-20 MB each). The overview's render-ahead (renderMix), background freeze (bgfRender) and drum pad renders make ~25 such contexts per
   benchmark look. A context made from a hidden same-origin frame IS freed when that frame is removed.
   So: offline contexts (longer than 4096 samples) are made from a hidden frame; the frame is retired after 8 contexts or 90 s, and removed
   once every render it made has finished (and 20 s after the last render when the app goes quiet). The context gets the page's own prototype,
   so every startRendering/audioWorklet patch of the page still runs and 'instanceof OfflineAudioContext' still holds; finished AudioBuffers
   get the page's AudioBuffer prototype. Short decode-only contexts (1 sample long, kept by some lanes for decodeAudioData) stay on the page.
   Off switch: UI.mgw=false (from the next context on). Counters: mgwStat(). ===== */
const MGW={cur:null,gens:new Set(),made:0,frames:0,freed:0,fail:0,dead:0,cut:0,ctx:0,per:8,age:90000,idle:20000,stale:300000,tm:0};
function mgwStat(){return{on:UI.mgw!==false,made:MGW.made,frames:MGW.frames,freed:MGW.freed,live:MGW.gens.size,fail:MGW.fail,dead:MGW.dead,cut:MGW.cut,ctxClosed:MGW.ctx,cur:MGW.cur?{n:MGW.cur.n,busy:MGW.cur.busy,wait:MGW.cur.wait.size}:null}}
function mgwNew(){const fr=document.createElement('iframe');fr.setAttribute('aria-hidden','true');fr.tabIndex=-1;fr.title='';
 fr.style.cssText='position:fixed;width:0;height:0;border:0;left:-9px;top:-9px;visibility:hidden;pointer-events:none';
 (document.body||document.documentElement).appendChild(fr);const W=fr.contentWindow,OA=W&&W.OfflineAudioContext;if(!OA){fr.remove();return null}
 const g={fr,OA,n:0,busy:0,wait:new Map(),t0:performance.now(),last:performance.now(),retired:false,dead:false};MGW.gens.add(g);MGW.frames++;return g}
function mgwGen(){let g=MGW.cur;if(g&&(g.n>=MGW.per||performance.now()-g.t0>MGW.age)){g.retired=true;MGW.cur=null;mgwSweep(g);g=null}
 if(!g){g=mgwNew();MGW.cur=g}return g}
/* a frame goes when it is retired (or quiet) and none of its contexts is rendering or waiting to start (one not started after 5 min is given up) */
function mgwSweep(g){if(g.dead)return;const now=performance.now();for(const[c,t] of g.wait)if(now-t>MGW.stale)g.wait.delete(c);
 if(g.busy>0||g.wait.size)return;if(!g.retired&&now-g.last<MGW.idle)return;
 g.dead=true;MGW.gens.delete(g);if(MGW.cur===g)MGW.cur=null;g.wait.clear();try{g.fr.remove()}catch(e){}g.fr=null;g.OA=null;MGW.freed++}
function mgwLater(){if(MGW.tm)return;MGW.tm=setTimeout(()=>{MGW.tm=0;for(const g of[...MGW.gens])mgwSweep(g);if(MGW.gens.size)mgwLater()},MGW.idle+500)}
{const OA=window.OfflineAudioContext;if(OA&&!OA.__mgw){
 const F=function OfflineAudioContext(...a){if(!new.target)throw new TypeError("Failed to construct 'OfflineAudioContext': Please use the 'new' operator");
  const o=a[0],len=a.length===1&&o&&typeof o==='object'?+o.length:+a[1];let g=null;
  if(new.target===F&&UI.mgw!==false&&len>=4096){try{g=mgwGen()}catch(e){g=null}}
  if(!g)return Reflect.construct(OA,a,new.target===F?OA:new.target);
  let oc;try{oc=Reflect.construct(g.OA,a)}catch(e){MGW.fail++;return Reflect.construct(OA,a)}
  Object.setPrototypeOf(oc,OA.prototype);
  try{if(typeof PWZ==='object'&&PWZ.off)PWZ.off.set(oc,{dur:oc.length/oc.sampleRate,until:performance.now()+120000})}catch(e){}
  Object.defineProperty(oc,'_mgw',{value:g,configurable:true});g.n++;g.last=performance.now();g.wait.set(oc,g.last);MGW.made++;mgwLater();return oc};
 F.prototype=OA.prototype;F.__mgw=1;try{Object.defineProperty(F,'length',{value:OA.length})}catch(e){}
 window.OfflineAudioContext=F;
 const P=OA.prototype,sr=P.startRendering;
 P.startRendering=function(){const g=this._mgw;if(!g)return sr.apply(this,arguments);
  if(g.dead){MGW.dead++;return Promise.reject(new DOMException('This render context was recycled before it started','InvalidStateError'))}
  g.wait.delete(this);g.busy++;g.last=performance.now();let p;try{p=sr.apply(this,arguments)}catch(e){g.busy--;mgwSweep(g);throw e}
  const fin=()=>{g.busy--;g.last=performance.now();mgwSweep(g);mgwLater()};
  return Promise.resolve(p).then(b=>{fin();try{if(b&&Object.getPrototypeOf(b)!==AudioBuffer.prototype)Object.setPrototypeOf(b,AudioBuffer.prototype)}catch(e){}return b},e=>{fin();throw e})}}}
/* the benchmark: Heavy looks are not traced unless the run asks for a trace of every look (a Heavy trace alone filled the 900 MB ring and
   pushed the Mac mini out of memory; Light and Normal traces show the same causes). UI.mgwHvTr=true traces Heavy again. */
try{const _bp=bmkPass;bmkPass=async function(o){try{if(o&&o.trace&&o.size==='heavy'&&UI.mgwHvTr!==true&&!(BMK.run&&BMK.run.o&&BMK.run.o.trace==='every')){o=Object.assign({},o,{trace:false});bmkLog('Heavy: no trace (task MGW: memory)')}}catch(e){}return _bp.apply(this,[o])}}catch(e){}
/* Leak 2: a closed AudioContext whose worklet loaded a module is never freed either, and it keeps every node still connected in it (delay
   lines, reverbs, buffers: ~100-250 MB for a song). restartAudio (the play/edit latency switch of lane J, buffer and rate changes) makes a
   new context each time (~2 per benchmark look). Nodes of a live context are noted (weakly) when they connect; right before that context
   closes they are all disconnected, so its graph can be freed even though Chromium keeps the context itself. Off: UI.mgwCut=false. */
{const AN=window.AudioNode&&AudioNode.prototype,AC=window.AudioContext&&AudioContext.prototype;
 if(AN&&AC&&AN.connect&&AC.close&&!AC.close.__mgw&&typeof WeakRef==='function'){
  const M=new WeakMap(),cn=AN.connect,cl=AC.close;
  AN.connect=function(){const c=this.context;if(c&&c.close===AC.close&&UI.mgwCut!==false){let e=M.get(c);if(!e){e={s:new Set(),w:new WeakSet(),n:0,hi:4096};M.set(c,e)}
    if(!e.w.has(this)){e.w.add(this);e.s.add(new WeakRef(this));if(e.s.size>e.hi){for(const r of e.s)if(!r.deref())e.s.delete(r);e.hi=Math.max(4096,e.s.size*2)}}}
   return cn.apply(this,arguments)};
  AC.close=function(){const e=M.get(this);if(e){M.delete(this);let n=0;for(const r of e.s){const x=r.deref();if(x){try{x.disconnect();n++}catch(err){}}}e.s.clear();MGW.cut+=n;MGW.ctx++}return cl.apply(this,arguments)};
  AC.close.__mgw=1}}
/* ===== end of task MGW ===== */
