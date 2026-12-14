/* ===== task VE0 (Ilja, 14 Dec 2026: value engine, docs/perf/value-engine-design.md section 4, row VE0): harness and counters. =====
   Lane 've', prefix ve / VE_HOOKS. Nothing here changes behaviour. UI.ve===true (default off) switches the counters on; with it off every
   wrapper below is one property read. The numbers are the BEFORE of the value engine: later VE tasks keep the old path as a slow
   cross-check and report disagreements through VE_HOOKS.cross(name, ok), which VE13 reads before the old path is deleted.
   veStat() -> {task, on, ve0:{on, since, n:{counter:count}, perSec:{...}, x:{name:{n,bad}}, params:N}, ...other tasks' providers}; veStat(true) also resets.
   Counted: changed() runs (and struct ones), nbKnobs / nbParams / nbSend runs, pmScan, paApply, mglPaintAuto, pcaPaint (+ controls it looked at /
   repainted). Everything is read by tools/native-lab/ve_same_check.py and ve_latency_probe.py (headless: page.evaluate('veStat()')). */
{
const V0={n:Object.create(null),x:Object.create(null),t0:performance.now()};
const on=()=>{try{return UI.ve===true}catch(e){return false}};
const bump=k=>{if(on())V0.n[k]=(V0.n[k]|0)+1};
const wrap=(name,get,set,fn)=>{try{const o=get();if(typeof o!=='function')return;set(function(){fn.apply(this,arguments);return o.apply(this,arguments)})}catch(e){console.warn('task VE0: '+name,e)}};
wrap('changed',()=>changed,f=>{changed=f},function(st){if(on()){bump('changed');if(st)bump('changedStruct')}});
wrap('nbKnobs',()=>nbKnobs,f=>{nbKnobs=f},()=>bump('nbKnobs'));
wrap('nbParams',()=>nbParams,f=>{nbParams=f},()=>bump('nbParams'));
wrap('nbSend',()=>nbSend,f=>{nbSend=f},()=>bump('nbSend'));
wrap('pmScan',()=>pmScan,f=>{pmScan=f},()=>bump('pmScan'));
wrap('paApply',()=>paApply,f=>{paApply=f},()=>bump('paApply'));
wrap('mglPaintAuto',()=>mglPaintAuto,f=>{mglPaintAuto=f},()=>bump('mglPaintAuto'));
wrap('pcaPaint',()=>pcaPaint,f=>{pcaPaint=f},()=>bump('pcaPaint'));
const core=()=>{const dt=Math.max(.001,(performance.now()-V0.t0)/1000),n={},ps={};for(const k in V0.n){n[k]=V0.n[k];ps[k]=+(V0.n[k]/dt).toFixed(2)}
  try{if(window.PCA_HOOKS){const p=PCA_HOOKS.stat();n.pcaSeen=p.seen;n.pcaPainted=p.painted}}catch(e){}
  let params=-1;try{params=PAREG.size}catch(e){}
  const x={};for(const k in V0.x)x[k]={n:V0.x[k].n,bad:V0.x[k].bad,last:V0.x[k].last};
  return{ve0:{on:on(),since:+dt.toFixed(2),n,perSec:ps,x,params}}};
const reset=()=>{V0.n=Object.create(null);V0.x=Object.create(null);V0.t0=performance.now()};
/* cross-check counter for the later tasks: VE_HOOKS.cross('nbKnobs.miss', ok, info) counts one comparison of the old path against the new one; bad when !ok */
const cross=(name,ok,info)=>{if(!on())return;const c=V0.x[name]||(V0.x[name]={n:0,bad:0,last:null});c.n++;if(!ok){c.bad++;c.last=info===undefined?null:info}};
const count=(k,d)=>{if(on())V0.n[k]=(V0.n[k]|0)+(d===undefined?1:d)};
/* contract with the other VE tasks: VE_HOOKS.stat is an ARRAY of providers (functions returning an object of counters); veStat(reset) merges them
   and, with reset, calls VE_HOOKS.resets[i](). A later task pushes its own provider; nobody else declares veStat. */
const H=window.VE_HOOKS=window.VE_HOOKS||{};H.stat=Array.isArray(H.stat)?H.stat:[];H.resets=Array.isArray(H.resets)?H.resets:[];
Object.assign(H,{cross,count,on,enable:b=>{UI.ve=b!==false;if(UI.ve===true)V0.t0=performance.now();return UI.ve}});
H.stat.push(core);H.resets.push(reset);
if(typeof window.veStat!=='function'||window.veStat.ve0)window.veStat=Object.assign(function veStat(rst){const r={task:'VE',on:on()};for(const f of H.stat){try{Object.assign(r,f())}catch(e){}}
  if(rst)for(const f of H.resets){try{f()}catch(e){}}return r},{ve0:1});
}
/* ===== end task VE0 ===== */
