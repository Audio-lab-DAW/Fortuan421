/* ===== task VE6 (Ilja, 14 Dec 2026: "one consolidated engine"; the value engine, docs/perf/value-engine-design.md section 4 row VE6, notes in docs/perf/value-engine-ve6.md) =====
   One controller tick, maps on parameter ids. Wrappers only: the Push, Mackie, Launchpad, OSC and generic-feedback painters stay their lanes' code; only WHEN they run moves here.
   TICK      one timer chain (33 ms, at most 30 runs a second) replaces the controllers' own small timers: the Push repaint 60 ms after every song change
             (P1.chT), mcSoon and lpSoon (33 ms each), the generic feedback queue (ctlFbQ's 33 ms), the OSC feedback (ftF39bFb's 60 ms) and the
             66 ms feedback poll while playing (ctlPoll). A trigger only sets a flag; the tick runs each flagged painter once. It runs while
             something is flagged, and all the time while playing with mapped feedback (controllers never sleep while playing, Ilja's rule);
             stopped and untouched it stops. A setTimeout chain, not the frame batch: frames stop behind or minimised, controllers must not.
   MAPS      every controller mapping also keeps the parameter id (m.pid, beside m.target). A mapped knob whose control is not on screen (device
             panel of another track, panel closed) still moves its parameter (through VE_HOOKS.set) and still sends its value back.
             A parameter set anywhere (VE1's 'set' event: automation, modulators, presets, other controllers) queues the feedback of its mappings.
   TOUCH     Push 1 encoder touch (notes 0 to 7, and the volume knob) and Mackie / HUI fader touch call VE_HOOKS.touch: real gesture begin and end.
   SWITCH    ON by default (Ilja, 14 Dec: fully integrated, nothing half-baked; cross-checked by tools/edits/ve6/ve6_test.py). UI.veCtl=false is the
             emergency fallback only: every old timer and path as before (the wrappers only count).
   COUNTERS  veStat().ve6: triggers by painter (trig) and runs (run), the old timers that would have been armed (old), ticks, idle stops, the
             latency from the first trigger to the run (latMax, ms), feedback queued by set events (evFb), moves and feedback through the pid
             (pidMove, pidFb), touches, and the cross-check pollMiss: a mapped value that changed without a set event or a repaint queuing it
             (a writer that goes round the registry; also VE_HOOKS.cross('ve6.poll', ..)). */
const VETK={T:0,t0:0,pk:0,f:{p1:0,mc:0,lp:0,osc:0,poll:0},idx:null,byPid:new Map(),tch:new Map(),ms:33,stale:30000,missIds:[],
  n:{ticks:0,stops:0,latMax:0,lat:0,evFb:0,pidFill:0,pidMove:0,pidFb:0,pollMiss:0,polls:0,touch:0,untouch:0,stale:0,err:0},
  trig:{p1:0,mc:0,lp:0,osc:0,fb:0,poll:0},run:{p1:0,mc:0,lp:0,osc:0,fb:0,poll:0},old:{p1:0,mc:0,lp:0,osc:0,fb:0,poll:0}};
function veTkOn(){try{return UI.veCtl!==false}catch(e){return false}}
function veTkArm(){if(!VETK.t0)VETK.t0=performance.now();if(VETK.T)return;VETK.T=setTimeout(veTkRun,VETK.ms)}
function veTkFlag(k){VETK.trig[k]++;VETK.f[k]=1;veTkArm()}
/* the one tick: each flagged painter once, then the feedback queue; re-arms only while there is work or the song plays with mapped feedback */
function veTkRun(){VETK.T=0;const N=VETK.n,now=performance.now();N.ticks++;if(VETK.t0){N.lat=now-VETK.t0;if(N.lat>N.latMax)N.latMax=N.lat}VETK.t0=0;
  const f=VETK.f,R=VETK.run,F={p1:f.p1,mc:f.mc,lp:f.lp,osc:f.osc,poll:f.poll};f.p1=f.mc=f.lp=f.osc=f.poll=0;
  const go=(k,fn)=>{if(!F[k])return;R[k]++;try{fn()}catch(e){N.err++;console.error('task VE6 '+k,e)}};
  go('p1',()=>p1All());go('mc',()=>mcAll());go('lp',()=>lpAll());go('osc',()=>ftF39bFb(true));
  const live=play.on&&CTL.fbn>0;if(live&&(++VETK.pk&1)===0){R.poll++;try{veTkPoll()}catch(e){N.err++}}
  if(CTL.fbq.size){R.fb++;try{ctlFbFlush()}catch(e){N.err++}}
  if(VETK.tch.size)veTkStale(now);
  if(live||f.p1||f.mc||f.lp||f.osc||CTL.fbq.size)veTkArm();else N.stops++}
/* while playing (every 2nd tick, 66 ms as ctlPoll did): mapped values that moved without anything queuing them; the event path's cross-check */
function veTkPoll(){const N=VETK.n,I=ctlIndex();N.polls++;let miss=0,id=null;
  for(const ms of I.byT.values())for(const m of ms){if(m.fb===false||(m.enc&&m.enc!=='abs')||CTL.fbq.has(m))continue;const v=ctlOutVal(m);
    if(v!=null&&CTL.sent.get(m.id)!==v){if(CTL.sent.has(m.id)){miss++;id=m.pid||m.target}ctlFbQ(m)}}
  if(miss){N.pollMiss+=miss;if(VETK.missIds.length<12&&!VETK.missIds.includes(id))VETK.missIds.push(id)}
  try{if(VE_HOOKS.cross)VE_HOOKS.cross('ve6.poll',!miss,id)}catch(e){}}
/* ---- the old triggers: a flag when the switch is on, the old timer (counted) when it is off ---- */
{const _s=mcSoon;mcSoon=function(){if(!veTkOn()){if(!MC.soonT)VETK.old.mc++;return _s.apply(this,arguments)}if(mcDevs().length)veTkFlag('mc')}}
{const _s=lpSoon;lpSoon=function(){if(!veTkOn()){if(!LPG.soonT)VETK.old.lp++;return _s.apply(this,arguments)}if(lpDevs().length)veTkFlag('lp')}}
{const _q=ctlFbQ;ctlFbQ=function(m){if(!veTkOn()){if(!CTL.fbT)VETK.old.fb++;return _q.apply(this,arguments)}
  if(m.fb===false||(m.enc&&m.enc!=='abs'))return;const d=ctlDevOf(m);if(!d||!d.out)return;CTL.fbq.add(m);VETK.trig.fb++;veTkArm()}}
{const _o=ftF39bFb;ftF39bFb=function(now){if(now||!veTkOn()){if(!now&&!FT39B.t)VETK.old.osc++;return _o.apply(this,arguments)}
  const c=ftF39bCfg();if(FT39B.on&&c.fb&&c.host)veTkFlag('osc')}}
{const _p=ctlPoll;ctlPoll=function(){if(!veTkOn()){if(!CTL.pollT)VETK.old.poll++;return _p.apply(this,arguments)}if(CTL.fbn)veTkFlag('poll')}}
/* the Push repaint the changed() wrappers arm (60 ms after the last change) becomes a flag; this wrapper sits inside VE1's outermost one */
{const _c=changed;changed=function(){const r=_c.apply(this,arguments);try{if(P1.chT){VETK.old.p1++;if(veTkOn()){clearTimeout(P1.chT);P1.chT=0;veTkFlag('p1')}}}catch(e){VETK.n.err++}return r}}
/* ---- maps on parameter ids ---- */
/* the parameter id of a mapping's target: device knobs by their effect id (track-independent), the rest through VE1's vePid while the control exists */
function veTkPid(id){if(typeof id!=='string'||id[0]==='@')return null;
  if(id.startsWith('fx:')){const s=id.slice(3);for(const t of S.tracks)for(const f of t.fx||[])if(f.id&&s.startsWith(f.id+':'))return'f:'+t.id+':'+f.id+':'+s.slice(f.id.length+1)}
  if(/^(hd:|hp:|mx:|ms$)/.test(id)||CT.has(id)){const p=vePid(id);return p&&VE.reg.has(p)?p:null}return null}
/* index pid -> mappings, rebuilt with ctlIndex; fills m.pid where it is missing (saved with the mapping the next time it is saved) */
function veTkIdx(I){if(I===VETK.idx)return;VETK.idx=I;const B=new Map();
  for(const ms of I.byT.values())for(const m of ms){if(!m.pid){const p=veTkPid(m.target);if(p){m.pid=p;VETK.n.pidFill++}}if(m.pid){let a=B.get(m.pid);if(!a)B.set(m.pid,a=[]);a.push(m)}}VETK.byPid=B}
{const _i=ctlIndex;ctlIndex=function(){const I=_i.apply(this,arguments);try{if(I!==VETK.idx)veTkIdx(I)}catch(e){VETK.n.err++}return I}}
/* a stand-in control for a mapping whose control is not on screen: reads and writes the parameter itself */
function veTkShim(m){if(!m||!m.pid||CT.has(m.target))return null;const r=VE_HOOKS.rec(m.pid),e=r&&r.e;if(!e||!e.spec)return null;const pid=m.pid;
  return{kind:'ve',label:pid,spec:e.spec,get:()=>e.get(),set:v=>{VE_HOOKS.set(pid,e.spec.n(v),'midi')}}}
function veTkWith(m,fn){const C=veTkShim(m);if(!C)return fn();Map.prototype.set.call(CT,m.target,C);try{return fn()}finally{if(CT.get(m.target)===C)Map.prototype.delete.call(CT,m.target)}}
{const _m=ctlMove;ctlMove=function(m,raw){if(!veTkOn()||!m)return _m.apply(this,arguments);const a=arguments,me=this;
  if(CT.has(m.target)){if(!m.pid){const p=veTkPid(m.target);if(p){m.pid=p;VETK.n.pidFill++;VETK.idx=null}}return _m.apply(me,a)}
  if(m.pid)VETK.n.pidMove++;return veTkWith(m,()=>_m.apply(me,a))}}
{const _v=ctlOutVal;ctlOutVal=function(m){if(!veTkOn()||!m||!m.pid||CT.has(m.target))return _v.apply(this,arguments);const a=arguments,me=this;VETK.n.pidFb++;return veTkWith(m,()=>_v.apply(me,a))}}
/* ---- touch: real gesture begin and end from Push encoders and Mackie / HUI faders ---- */
function veTkTouch(key,cid,on,src){if(!veTkOn())return;const T=VETK.tch,o=T.get(key);
  if(o){T.delete(key);VETK.n.untouch++;try{VE_HOOKS.touch(o.pid,false,src)}catch(e){}}
  if(!on||!cid)return;const pid=veTkPid(cid);if(!pid)return;if(VE_HOOKS.touch(pid,true,src)){T.set(key,{pid,t:performance.now(),src});VETK.n.touch++;veTkArm()}}
function veTkStale(now){for(const[k,o]of[...VETK.tch])if(now-o.t>VETK.stale){VETK.tch.delete(k);VETK.n.stale++;try{VE_HOOKS.touch(o.pid,false,o.src)}catch(e){}}}
/* the control a Push knob moves right now: the same order as p1gKnob (Scales page: none; a mapping learned on the Push; track row; device bank) */
function veTkP1Id(d,k){try{const st=d.p1;if(!st||st.scales)return null;if(k==='tvol')return p1vId(d);if(k[0]!=='e')return null;const i=+k.slice(1),b=p1b(d);
  const M=p1gMap(d,P1.ENC[i]);if(M)return M.target;
  if(p1cOn(d)||b.em!=='dev'){const t=p1bRow(d)[i];return t?(b.em==='pan'?'hp:':'hd:')+t.id:null}return p1bParams(d).ids[i]||null}catch(e){return null}}
{const _t=p1gTouch;p1gTouch=function(d,k,on){try{if(veTkOn())veTkTouch('p1:'+(d&&d.id)+':'+k,on?veTkP1Id(d,k):null,on,'push')}catch(e){VETK.n.err++}return _t.apply(this,arguments)}}
{const _t=mcTouch;mcTouch=function(d,i,on){try{if(veTkOn()){const t=i===8?null:mcStrip(d,i);veTkTouch('mc:'+(d&&d.id)+':'+i,i===8?'ms':t?'hd:'+t.id:null,on,'mackie')}}catch(e){VETK.n.err++}return _t.apply(this,arguments)}}
/* ---- the parts that lean on task VE1 run once the main script has run, so the order of the VE blocks in the file does not matter ---- */
function veTkHook(){if(VETK.hooked)return;VETK.hooked=1;const H=window.VE_HOOKS;if(!H||!H.sub){VETK.n.err++;return}
  /* VE1's value work for controllers (a held changed(false) during a gesture): the same triggers */
  const L=H.onValue||[],i=L.findIndex(x=>x.k==='ctl');if(i>=0&&!L[i].ve6){const old=L[i].f;
    L[i]={k:'ctl',ve6:1,f(){if(!veTkOn())return old.apply(this,arguments);if(!CTL.devs.size)return;veTkFlag('p1');mcSoon();lpSoon();if(FT39B.on)ftF39bFb(false)}}}
  /* a parameter set anywhere queues its mappings' feedback (controls that are not drawn included) */
  H.sub('set',rec=>{if(!CTL.fbn||!veTkOn())return;const I=ctlIndex();if(I!==VETK.idx)veTkIdx(I);const ms=VETK.byPid.get(rec.pid);if(!ms)return;
    for(const m of ms)if(m!==CTL.mv&&m.fb!==false){VETK.n.evFb++;ctlFbQ(m)}});
  /* VE1's changed() wrapper stays the outermost one */
  try{if(H.seat&&changed!==VE.wf)H.seat()}catch(e){}}
queueMicrotask(()=>{try{veTkHook()}catch(e){VETK.n.err++;console.error('task VE6 hooks',e)}});
/* ---- counters ---- */
{const H=window.VE_HOOKS=window.VE_HOOKS||{};H.stat=H.stat||[];H.resets=H.resets||[];H.tick=veTkArm;H.ctlPid=veTkPid;
  H.stat.push(()=>({ve6:Object.assign({on:veTkOn(),running:!!VETK.T,maps:VETK.byPid.size,touching:VETK.tch.size,trig:Object.assign({},VETK.trig),run:Object.assign({},VETK.run),old:Object.assign({},VETK.old),missIds:VETK.missIds.slice()},VETK.n)}));
  H.resets.push(()=>{for(const k in VETK.n)VETK.n[k]=0;for(const o of[VETK.trig,VETK.run,VETK.old])for(const k in o)o[k]=0;VETK.missIds=[]})}
/* ===== end of task VE6 ===== */
