/* ===== task OMT (14 Dec 2026): main-thread cost on the old Intel Mac (benchmark B1 1.455, MacBook Pro 2017; brief OPUS 3) and the
   background rules there. Nothing here changes how the app looks or works on a fast computer. Switches (false = as before):
   UI.omtLsp   the Mixer button's red clip flash relights only the transport bar (it relit every room, all track headers too: 22 ms a frame on the MacBook)
   UI.omtCap   a fader cap that automation moves relights the Mixer only when it moved 1.5 % or more (and once when it comes to rest)
   UI.omtUvp   glass page copies (the picture behind a floating window while playing) wait 20x their own cost before the next one
   UI.omtIv    instrument pictures (devices panel) at most 30 a second while the page struggles (PR4 engine: frames slower than ~26 ms)
   UI.omtBg    behind another window: 30 frames a second counted from the last frame (was: every 2nd refresh, so late frames halved the rate),
               and when one frame costs more than ~27 ms a whole refresh is left free after it, so timers, sound and controllers always get their turn
   UI.omtGate  minimised or hidden (the frame gate shut): the frame limit no longer asks the browser for a frame every refresh
   Names start with omt / OMT. ===== */
const OMT={la:0,t:-1,v:true,cap:new Set(),capT:0,n:{capSkip:0,capLit:0,uvpWait:0,ivSkip:0,bgSkip:0,bgRun:0,gate:0}};
function omtOn(k){try{return UI['omt'+k]!==false}catch(e){return true}}
/* the light engine's watcher asks this for a fader cap's style write: true = no relight now (it moved less than 1.5 %); the last small move is relit 0.4 s after the cap stops */
function omtCapSkip(el,room){if(!omtOn('Cap'))return false;const s=el.getAttribute('style')||'',v=s.match(/-?\d+(?:\.\d+)?/g)||[],L=el._omtCap;
 if(L&&L.s===s.replace(/-?\d+(?:\.\d+)?/g,'#')&&L.v.length===v.length){let d=0;for(let i=0;i<v.length;i++)d=Math.max(d,Math.abs(v[i]-L.v[i]));
  if(d<1.5){OMT.n.capSkip++;OMT.cap.add([el,room]);clearTimeout(OMT.capT);OMT.capT=setTimeout(omtCapRest,400);return true}}
 el._omtCap={s:s.replace(/-?\d+(?:\.\d+)?/g,'#'),v:v.map(Number)};OMT.n.capLit++;return false}
function omtCapRest(){const L=[...OMT.cap];OMT.cap.clear();const seen=new Set();for(const[el,room]of L){if(seen.has(room)||!el.isConnected)continue;seen.add(room);el._omtCap=null;room.flatDirty=true;try{LSP_HOOKS.touch(el)}catch(e){}}}
/* glass page copies: a copy that took X ms waits 20 X before the next (fast computers: a few ms, so the old 0.5 s while playing stays) */
try{const _pp=uvPPaint;uvPPaint=function(T){const a=performance.now();try{return _pp.apply(this,arguments)}finally{try{if(omtOn('Uvp')&&T){const ms=performance.now()-a,dt=play.on?UVP.dtPlay:UVP.dt,w=Math.min(5000,ms*20)-dt;if(w>0){T.t=performance.now()+w;OMT.n.uvpWait++}}}catch(e){}}}}catch(e){console.warn('task OMT uvp',e)}
/* instrument pictures: at most 30 a second while the page struggles (the same PR4 rate engine as the bubbles and the visualizer) */
try{const _iv=drawIV;drawIV=function(){if(omtOn('Iv')&&pr4Skip('omtIv',30)){OMT.n.ivSkip++;return}return _iv.apply(this,arguments)}}catch(e){console.warn('task OMT iv',e)}
/* behind: 30 a second counted from the last frame; a frame that costs more than 80 % of that (MTC's measure: frame start to the first task after it) gets one free refresh after it */
try{const _g=pr3DynGate;pr3DynGate=function(now){if(!(typeof BGR==='object'&&BGR.on)||!omtOn('Bg'))return _g.apply(this,arguments);if(OMT.t===now)return OMT.v;OMT.t=now;
  let hz=60;try{hz=FPS.real||FPS.hz||60}catch(e){}const vs=1000/hz,per=Math.max(1,Math.round(hz/30))*vs;let c=0;try{c=window.MTC&&MTC.cap?MTC.cap.c||0:0}catch(e){}
  const v=!OMT.la||now<OMT.la||now-OMT.la>=Math.max(per-vs*.5,c>per*.8?Math.min(1000,c+vs):0);if(v){OMT.la=now;OMT.n.bgRun++}else OMT.n.bgSkip++;return OMT.v=v}}catch(e){console.warn('task OMT bg',e)}
/* the frame gate shut (minimised, hidden): let the frame through to the queue instead of asking for the next refresh again and again */
try{const _pg=AO.pcu.g;if(typeof _pg==='function')AO.pcu.g=function(t){if(AO.gate&&omtOn('Gate')){OMT.n.gate++;return false}return _pg.apply(this,arguments)}}catch(e){console.warn('task OMT gate',e)}
window.OMT_HOOKS={st:OMT,n:()=>({...OMT.n})};
/* ===== end of task OMT ===== */
