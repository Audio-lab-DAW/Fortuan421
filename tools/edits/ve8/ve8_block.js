/* ===== task VE8 (the value engine, docs/perf/value-engine-design.md section 4 row VE8; Ilja, 14 Dec 2026: fully integrated, nothing half-baked)
   421Thalamus reports the values that sound (alengine 1.46). After every handle table ('pmap', task VE4) the page asks for the report
   ('pvsub' on, all); the engine's meter line then carries "pv":[gen, h,q, h,q, ...] about 30 times a second: every target of the
   modulation graph (a lane, a modulator or a macro drives it) whose sounding value moved by more than 1/2048, q = value (0..1) x 4095,
   in time with the sound also for tracks rendered ahead (the two buffers). "pvf" is the play frame the values belong to.
   nbMIn hands it here: VE_HOOKS.rep.get(pid) is the value that sounds (0..1, null: not reported), all() every one, sub(fn) calls
   fn([pid,v,pid,v,...], frame) for each report (task VE10's ring, the controller tick and VE9 subscribe; nothing on the page writes the
   song from it), frame() the last pvf, stat() the counts (also veStat().ve8): page.stale and page.unknown stay 0.
   ON by default (Ilja's rule); UI.vePvr=false turns the report off in the engine too. An older engine (no "pvr" in its status) sends
   none and nothing here runs. No timer, no loop, no DOM: it only reads the meter line it is given. ===== */
const VE8={gen:-1,val:new Map(),f:0,subs:[],sub:false,n:{lines:0,vals:0,stale:0,unknown:0,subs:0,unsubs:0,err:0,maxVals:0}};
function vePvrCan(){try{return !!(NBE.on&&NBE.st&&NBE.st.pvr)}catch(e){return false}}
function vePvrOn(){let on=true;try{on=UI.vePvr!==false}catch(e){}return on&&vePvrCan()}
function vePvrAsk(all){try{const A=nbApi();if(!A||typeof A.cmd!=='function'||!vePvrCan())return false;const on=vePvrOn();
  if(!on&&!VE8.sub)return false;VE8.sub=on;if(on)VE8.n.subs++;else VE8.n.unsubs++;
  Promise.resolve(A.cmd('pvsub',{on,all:!!all})).catch(()=>{});return true}catch(e){VE8.n.err++;return false}}
function vePvrIn(e){const a=e&&e.pv;if(!Array.isArray(a)||a.length<3)return;VE8.n.lines++;
  if(!vePvrOn()){if(VE8.sub)vePvrAsk(false);return}
  let g=-1;try{g=VE4.gen}catch(er){}
  if(+a[0]!==g){VE8.n.stale++;return}
  if(VE8.gen!==g){VE8.gen=g;VE8.val.clear()}
  let pid=null;try{pid=VE4.pid}catch(er){}
  const out=[];
  for(let i=1;i+1<a.length;i+=2){const p=pid&&pid[a[i]];if(!p){VE8.n.unknown++;continue}const v=a[i+1]/4095;VE8.val.set(p,v);out.push(p,v)}
  VE8.n.vals+=out.length/2;if(out.length/2>VE8.n.maxVals)VE8.n.maxVals=out.length/2;
  if(e.pvf!=null)VE8.f=+e.pvf;
  for(const fn of VE8.subs){try{fn(out,VE8.f)}catch(er){VE8.n.err++}}}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.pv)vePvrIn(e)}catch(err){VE8.n.err++}return r}}
function vePvrStat(){let e=null;try{e=NBE.st&&NBE.st.pvr||null}catch(er){}return{on:vePvrOn(),can:vePvrCan(),sub:VE8.sub,gen:VE8.gen,shown:VE8.val.size,page:Object.assign({},VE8.n),engine:e}}
try{const H=window.VE_HOOKS=window.VE_HOOKS||{};
  /* every new handle table (task VE4's map): the values of this generation, all of them once */
  if(H.pv&&typeof H.pv.map==='function'&&!H.pv.map._ve8){const _m=H.pv.map;H.pv.map=function(gen){const r=_m.apply(this,arguments);
      Promise.resolve(r).then(x=>{if(x&&x.ok){VE8.gen=-1;VE8.val.clear();vePvrAsk(true)}}).catch(()=>{});return r};H.pv.map._ve8=1}
  H.rep={can:vePvrCan,on:vePvrOn,get:p=>VE8.val.has(p)?VE8.val.get(p):null,all:()=>new Map(VE8.val),frame:()=>VE8.f,
    sub:fn=>{if(typeof fn==='function')VE8.subs.push(fn);return()=>{const i=VE8.subs.indexOf(fn);if(i>=0)VE8.subs.splice(i,1)}},ask:vePvrAsk,stat:vePvrStat};
  H.stat=Array.isArray(H.stat)?H.stat:[];H.resets=Array.isArray(H.resets)?H.resets:[];H.stat.push(()=>({ve8:vePvrStat()}));H.resets.push(()=>{for(const k in VE8.n)VE8.n[k]=0})}catch(e){}
/* ===== end of task VE8 ===== */
