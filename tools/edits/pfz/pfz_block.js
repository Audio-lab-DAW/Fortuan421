/* ===== task PFZ (Ilja, 20 Dec 2026; benchmark B1 on 1.761: "Minimised: page frames 39 -> NOT zero", "Behind: NOT 30 fps in even steps",
   Mixer open 363-604 ms over several frames: see 3) =====
   1. Minimised and playing still drew 2-5 frames a second, 20-70 ms each. Cause: while anything counted as a job (any offline render,
      such as the loudness map or render ahead, or any download) the app pumped ALL waiting frame callbacks every 250 ms, the whole
      frame loop and every draw loop with them. Now, when the only "jobs" are such renders and downloads, the pump runs only callbacks
      that were asked for from outside a frame (a timer, a finished render, a message: work that waits for "the next frame"); callbacks
      a frame asked for itself (the draw loops) and the few draw loops that restart from a timer (PFZ.vis, by name) stay parked until
      the window is back. PFZ_HOOKS.pumped() names what the pump still ran. A real job (export, bounce, freeze, the busy
      card) pumps everything as before. Sound, timers and controllers are untouched. UI.pfzPump=false = old.
   2. Behind another window with a frame that costs more than 27 ms, the step followed the measured cost frame by frame (37 / 42 / 46 ms
      mixed). Now the step is a whole number of screen refreshes that is HELD: longer when three frames in a row need it,
      shorter again only after 1 s of needing less. 30 a second when the frame fits (as before). UI.pfzBg=false = old.
   3. (measured, not changed) One Mixer open runs the size fit 8 times (the rebuild, timers at 0 / 80 / 220 ms, the master's size observer),
      each a chain of 13 wrappers that writes classes and then reads boxes (a forced layout of all strips; mfbFh also reads inside sleeping
      strips). Leaving out repeated fits was tried and taken out: between the fits the Mixer really changes (window size, master height) and
      --fh / --mfbFh do not settle (128 <-> 135 px), so no fit could be proven redundant. For the Mixer lane: one read-then-write pass.
   UI.pfzX=false = all of task PFZ off. Counters: PFZ_HOOKS.n(). Edit script tools/edits/pfz/pfz_edit.py, measurements tools/perf/pfz/. ===== */
const PFZ={n:{pumpAll:0,pumpRun:0,pumpPark:0,bgRun:0,bgSkip:0,bgStep:0},fr:new Map(),pn:{},vis:/^(lfTk|pfbTick|lspPass|lspFadTick|lfMvTick|sseFrame|vizFrame|frame|glfTick|gleFeed|uvPRun|pr3FrLoop|pr4Loop|mtrPv)$/,inCb:0,ovf:false,
 bg:{t:-1,v:true,la:0,n:0,up:0,dnT:0,dnMax:0}};
function pfzOn(k){try{return UI.pfzX!==false&&UI['pfz'+k]!==false}catch(e){return true}}
/* --- 1. the background pump --- */
function pfzUserJob(){try{if(EXFZ||FRZBUSY||RB.act>0||BUSYN>0||(VAI&&VAI.busy))return true}catch(e){}try{return AOS.jobs.size>0}catch(e){return false}}
try{const _r=window.requestAnimationFrame,_c=window.cancelAnimationFrame,B=AO.pcu,_tm=B.tm,_p=AO.pump;
 /* a frame asked for from outside a frame callback is marked; the mark goes when it runs or is cancelled */
 window.requestAnimationFrame=function(f){const id=_r.apply(this,arguments);if(!PFZ.inCb){if(PFZ.fr.size>4000){PFZ.fr.clear();PFZ.ovf=true}PFZ.fr.set(id,f&&f.name||'')}return id};
 window.cancelAnimationFrame=function(id){PFZ.fr.delete(id);return _c.apply(this,arguments)};
 B.tm=function(f,t,id){PFZ.inCb++;try{return _tm?_tm.call(this,f,t,id):f(t)}finally{PFZ.inCb--;PFZ.fr.delete(id)}};
 AO.pump=function(){if(!pfzOn('Pump')||PFZ.ovf||pfzUserJob()){PFZ.n.pumpAll++;PFZ.fr.clear();return _p.apply(this,arguments)}
  const L=[...AO.q],t=performance.now();
  for(const[id,f]of L){const nm=PFZ.fr.get(id);if(nm===undefined||PFZ.vis.test(nm)){PFZ.n.pumpPark++;continue}/* a draw loop: parked */PFZ.fr.delete(id);PFZ.pn[nm]=(PFZ.pn[nm]||0)+1;if(!AO.q.delete(id))continue;PFZ.n.pumpRun++;
   PFZ.inCb++;try{f(t)}catch(e){console.error('AudioLab frame',e)}finally{PFZ.inCb--}}};
 {const _f=aoFront;aoFront=function(){const r=_f.apply(this,arguments);PFZ.fr.clear();PFZ.ovf=false;return r}}
}catch(e){console.error('task PFZ pump',e)}
/* --- 2. behind: a held, even step --- */
try{const _g=pr3DynGate;pr3DynGate=function(now){if(!(typeof BGR==='object'&&BGR.on)||!pfzOn('Bg')){PFZ.bg.la=0;PFZ.bg.n=0;return _g.apply(this,arguments)}
  const G=PFZ.bg;if(G.t===now)return G.v;G.t=now;
  let hz=60;try{hz=FPS.real||FPS.hz||60}catch(e){}const vs=1000/hz,k=Math.max(1,Math.round(hz/30));let c=0;try{c=window.MTC&&MTC.cap?MTC.cap.c||0:0}catch(e){}
  const need=c>k*vs*.8?Math.max(k,Math.min(Math.ceil(1000/vs),Math.ceil((c+vs)/vs-.05))):k;/* refreshes a frame needs */
  if(!G.n)G.n=need;
  if(need>G.n){if(++G.up>=3){G.n=need;G.up=0;G.dnT=0;PFZ.n.bgStep++}}else G.up=0;
  if(need<G.n){if(!G.dnT){G.dnT=now;G.dnMax=need}else{if(need>G.dnMax)G.dnMax=need;if(now-G.dnT>=1000){G.n=G.dnMax;G.dnT=0;PFZ.n.bgStep++}}}else G.dnT=0;
  const v=!G.la||now<G.la||now-G.la>=G.n*vs-vs*.5;if(v){G.la=now;PFZ.n.bgRun++}else PFZ.n.bgSkip++;return G.v=v};
 try{Object.defineProperty(pr3DynGate,'name',{value:'pr3DynGate'})}catch(e){}}catch(e){console.error('task PFZ behind',e)}
window.PFZ_HOOKS={st:PFZ,n:()=>({...PFZ.n}),on:pfzOn,pumped:()=>({...PFZ.pn}),vis:re=>{if(re instanceof RegExp)PFZ.vis=re;return PFZ.vis}};
/* ===== end of task PFZ ===== */
