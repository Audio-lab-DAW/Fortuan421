/* ===== task WLA (Ilja 16 Dec 2026, 23:54 Brussels): "While I'm not warping, it shouldn't say warping…, that's only when it's loading";
   "there should be faint lines if you warped something"; "I click Apply to clips, I click the X and it doesn't show that you warped".
   Cause: the warp view shows the warp from its live drag picture (wzPrev) until the worker's render is back; a render that never came back
   (a worker error, a hung stretch core, or warpDone throwing on the reply) left the clip on "warping…" for good and, once the view closed,
   showed the unwarped source wave. Fixes:
   1. "warping…" only while a render of the clip's current markers is really queued or running (wlaBusy).
   2. Every render comes back: the worker answers even when a renderer throws (Smooth fallback, see warpWorker), a reply that fails in
      warpDone is cleaned up, and a job with no answer after wlaLimit() is dropped and the worker started again. A clip whose render failed
      twice is rendered with the plain (Smooth) renderer under its own key, so it still plays warped.
   3. Until its render is back, a warped clip is DRAWN from its markers (the same picture as the drag preview), in the arrangement too,
      so closing the warp view never shows it unwarped. Drawing only: playback waits for the render as before.
   4. Faint marker lines on warped clips in the arrangement (drawClip, task WZ/SWV hairline: stronger).
   Off switch: UI.wlaX=false. Test: tools/ui-tests/taskWLA.py. */
var WLA={t0:new Map()/* job id -> {t,k,cid} */,fail:new Map()/* key -> failures */,alias:new Map()/* job id -> real key */,pv:new Map()/* clip id -> {k,v} */,draw:0,lost:0,warned:new Set()};
function wlaOn(){return UI.wlaX!==false}
/* a render of the clip's current markers is queued (WARPT), waiting for its unit (WFX.wait) or running (WARPQ.jobs) */
function wlaBusy(c){if(!c||!c.warp||!c.warp.on||c.notes)return false;const k=warpKey(c);if(WARPBUF.has(k))return false;if(WARPQ.jobs.has(k)||WARPT.has(c.id))return true;
  try{if(typeof WFX==='object'){const u=wfxU(c);if(WFX.wait.has(u))return true}}catch(e){}return false}
/* show "warping…" on this clip? */
function wlaShow(c){return wlaOn()?wlaBusy(c):!WARPBUF.has(warpKey(c))}
/* how long a render may take before it counts as lost: 30 s plus 2 s per second of audio */
function wlaLimit(cid){if(UI.wlaMs>0)return UI.wlaMs;let d=0;try{const c=wzClipById(cid);if(c)d=c.dur||((BUFS.get(c.buf)||{}).buf||{}).duration||0}catch(e){}return 30000+Math.min(600,d)*2000}
function wlaClean(id,key){if(key!=null&&WARPQ.jobs.get(key)===id)WARPQ.jobs.delete(key);WLA.t0.delete(id);const rk=WLA.alias.get(id);WLA.alias.delete(id);if(rk!=null&&WARPQ.jobs.get(rk)===id)WARPQ.jobs.delete(rk);
  if(typeof WFX==='object'){WFX.pm.delete(id);try{wfxDone({id,cid:null})}catch(e){}}}
function wlaFail(key,cid,why){const n=(WLA.fail.get(key)||0)+1;WLA.fail.set(key,n);if(WLA.fail.size>200)WLA.fail.delete(WLA.fail.keys().next().value);
  if(cid!=null){WRPLAST.delete(cid)/* the next render is a whole one, not a part spliced onto the last */}console.warn('Fortuan warp: render '+(n>1?'failed again':'failed')+' ('+why+')');dirty=true}
/* worker replies: a failed one is cleaned up instead of leaving the job open; a reply made under a stand-in key is stored under the real one */
{const _wd=warpDone;warpDone=function(e){const d=e&&e.data;WLA.rep=performance.now();if(!wlaOn()||!d||d.t==='ons')return _wd.apply(this,arguments);
  const rk=WLA.alias.get(d.id);if(rk!=null){WLA.alias.delete(d.id);if(WARPQ.jobs.get(d.key)===d.id)WARPQ.jobs.delete(d.key);WARPQ.jobs.set(rk,d.id);d.key=rk}WLA.t0.delete(d.id);
  if(d.fail||!d.out||!d.out.length||!d.out[0]||!d.out[0].length){wlaClean(d.id,d.key);wlaFail(d.key,d.cid,d.err||'no audio');return}
  try{const r=_wd.apply(this,arguments);WLA.fail.delete(d.key);WLA.okR=1;return r}catch(er){console.error('Fortuan warp reply',er);wlaClean(d.id,d.key);wlaFail(d.key,d.cid,String(er&&er.message||er))}}}
/* every render start is timed; a key that failed twice renders with the plain renderer (no stretch core, no part splice) */
{const _r=warpRun;warpRun=function(c){if(!wlaOn()||!c||!c.warp||!c.warp.on||c.notes)return _r.apply(this,arguments);const k=warpKey(c);if(WARPBUF.has(k)||WARPQ.jobs.has(k))return _r.apply(this,arguments);
  const n=WLA.fail.get(k)||0;if(n>=4)return;/* gave up on these markers: the next edit tries again */const s0=WARPQ.seq;let r;
  if(n>=2){const wx=UI.wseX,wp=UI.wfxPart;UI.wseX=false;UI.wfxPart=false;try{r=_r.apply(this,arguments)}finally{if(wx===undefined)delete UI.wseX;else UI.wseX=wx;if(wp===undefined)delete UI.wfxPart;else UI.wfxPart=wp}
    if(WARPQ.seq!==s0){const id=WARPQ.seq;for(const[kk,v]of WARPQ.jobs)if(v===id&&kk!==k){WARPQ.jobs.delete(kk);WARPQ.jobs.set(k,id);WLA.alias.set(id,k);break}if(!WLA.warned.has(c.id)){WLA.warned.add(c.id);toast('The warp of '+(c.name||'this clip')+' did not render in its mode, so it plays with the Smooth renderer for now.')}}}
  else r=_r.apply(this,arguments);
  if(WARPQ.seq!==s0)WLA.t0.set(WARPQ.seq,{t:performance.now(),k,cid:c.id});return r}}
/* v1.723 (Ilja 17 Dec 01:55: renders never finished at all on his Mac, every warped clip stuck on "warping…", the view showing only the drag
   picture): the worker carries the Complex stretch core (#wseCore) in its own code. If that worker cannot start or throws outside a job, or
   stops answering twice, it is started again WITHOUT the core: Complex then falls back to the plain renderer, which every browser runs.
   The reason is written to the console ('Fortuan warp worker') so a report shows it. */
function wlaReset(why){try{if(WARPQ.w)WARPQ.w.terminate()}catch(e){}WARPQ.w=null;for(const[id,j]of [...WLA.t0])wlaClean(id,j.k);for(const[k,id]of [...WARPQ.jobs])wlaClean(id,k);WARPQ.jobs.clear();
  for(const[b,o]of [...WRPON])if(o==='p')WRPON.delete(b);if(typeof WFX==='object'){WFX.run.clear();WFX.wait.clear()}console.warn('Fortuan warp worker restarted: '+why)}
function wlaNoCore(why){if(WLA.noCore)return;WLA.noCore=1;WSE.src='';console.error('Fortuan warp worker: started without the Complex core ('+why+')');try{toast('Complex warping could not start here, so warped clips use the Smooth renderer for now. Everything else works.')}catch(e){}}
{const _w=warpWorker;warpWorker=function(){const had=!!WARPQ.w,w=_w.apply(this,arguments);if(!had&&w&&wlaOn()&&!w._wla){w._wla=1;
  w.addEventListener('error',e=>{try{e.preventDefault()}catch(x){}const m=String(e&&e.message||'error');console.error('Fortuan warp worker error: '+m+(e&&e.lineno?' (line '+e.lineno+')':''));if(WARPQ.w!==w)return;
    if(!WLA.noCore)wlaNoCore(m);wlaReset(m);WLA.lost++;try{warpSync(true)}catch(x){}});
  w.addEventListener('messageerror',()=>console.error('Fortuan warp worker: a reply could not be read'))}return w}}
/* the once-a-second warp check also drops renders that never answered and starts the worker again */
function wlaWatch(){if(!wlaOn()||!WLA.t0.size)return;const now=performance.now();let lost=null;for(const j of WLA.t0.values())if(!lost||j.t<lost.t)lost=j;/* v1.722: the worker works its queue one job at a time, so only "no answer at all" counts: time since the oldest open job was sent or since the last answer, whichever is later */
  const lim=WLA.okR||UI.wlaMs>0?wlaLimit(lost.cid):Math.min(wlaLimit(lost.cid),10000)/* no render has come back from this worker yet: 10 s */;if(!lost||now-Math.max(lost.t,WLA.rep||0)<=lim)return;
  WLA.lost++;wlaReset('no answer');if(WLA.lost>=2||!WLA.okR)wlaNoCore(WLA.okR?'no answer twice':'no render ever came back');
  wlaFail(lost.k,lost.cid,'no answer after '+Math.round((now-lost.t)/1000)+' s');try{warpSync(true)}catch(e){}}
{const _s=warpSync;warpSync=function(){try{wlaWatch()}catch(e){console.error('Fortuan warp watch',e)}return _s.apply(this,arguments)}}
/* drawing a warped clip whose render is not back yet: its markers laid over the source wave (task WZ's drag picture), one per clip */
function wlaPrev(c){let e=WLA.pv.get(c.id);const k=warpSig(c);if(e&&e.k===k)return e.v;const sk=WZ.pvK,sv=WZ.pvV;WZ.pvK=null;WZ.pvV=null;let v=null;try{v=wzPrev(c)}catch(er){}finally{WZ.pvK=sk;WZ.pvV=sv}
  if(!v||!v.wzB)return null/* v1.722: the source's bands are not made yet: draw as before instead of a flat outline */;WLA.pv.delete(c.id);WLA.pv.set(c.id,{k,v});if(WLA.pv.size>32)WLA.pv.delete(WLA.pv.keys().next().value);return v}
{const _sv=srcView;srcView=function(c){if(WLA.draw&&wlaOn()&&c&&c.warp&&c.warp.on&&!c.notes&&Array.isArray(c.warp.pts)&&c.warp.pts.length>1&&!WARPBUF.has(warpKey(c))&&UI.wlaPv===true/* v1.722: off by default, the stand-in picture drew flat waves with a line through the middle (Ilja 17 Dec 01:24) */){const v=wlaPrev(c);if(v)return v}return _sv.apply(this,arguments)}}
{const _d=drawClip;drawClip=function(){WLA.draw++;try{return _d.apply(this,arguments)}finally{WLA.draw--}}}
/* a cached clip picture is made again when "warping…" comes or goes */
{const _s=clipSig;clipSig=function(t,c){const r=_s.apply(this,arguments);try{if(c&&c.warp&&c.warp.on&&!c.notes)return r+(wlaShow(c)?'|wl1':'|wl0')}catch(e){}return r}}
window.WLA_HOOKS={busy:wlaBusy,show:wlaShow,watch:wlaWatch,state:()=>({jobs:WARPQ.jobs.size,timed:WLA.t0.size,fail:WLA.fail.size,lost:WLA.lost,pv:WLA.pv.size})};
/* ===== end task WLA ===== */
