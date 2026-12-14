// for: task VE4
/* task VE4 test body, run in the page by ve4_test.py (AudioLab.run). A pretend 421Thalamus (alengine 1.42 protocol: project, params, pmap,
   pv, ph, status) keeps a model of every value it was given, the way the engine applies them (params merge by key; pv by handle through the
   pmap table of the current generation; a project load lets the table go). The page's values are compared with the model after each step:
   what the page shows must be what the engine got. Old path (UI.veNb=false) against the new one: messages, round trips, latency. */
async()=>{const out={};const sl=ms=>new Promise(r=>setTimeout(r,ms));
 const M={},C={proj:0,params:0,parVals:0,pv:0,pvVals:0,pmap:0,stale:0,unknown:0,holds:0,lastPv:0,lastPar:0,gens:[]};let tab=null,pvOn=true;
 const flatP=P=>{const o={};for(const k in P){const a=k.split('|'),w=a[1];let v;try{v=JSON.parse(P[k])}catch(e){continue}
   if(w==='fx'||w==='inst'){for(const x in v)o[k+'|'+x]=v[x]}else o[k]=v}return o};
 const RT=2;   /* a params round trip, ms (the real one is a few ms) */
 const A={on:()=>()=>{},start:async()=>({ok:true}),stop:async()=>({ok:true}),
   project:async(sc)=>{C.proj++;tab=null;for(const k in M)delete M[k];Object.assign(M,flatP(nbVals(sc)));return{ok:true,skipped:[]}},
   pv(o){if(!pvOn)return;if(o.e){C.pv++;if(!tab||+o.gen!==tab.gen){C.stale++;return}const e=o.e;for(let i=0;i+2<e.length;i+=3){const x=tab.H.get(e[i]);if(!x){C.unknown++;continue}M[x]=e[i+2];C.pvVals++}C.lastPv=performance.now()}
     else if(o.h!=null){if(tab&&+o.gen===tab.gen)C.holds++;else C.stale++}},
   cmd:async(n,o)=>{o=o||{};
     if(n==='status')return{ok:true,rate:48000,buffer:128,pv:pvOn?{gen:tab?tab.gen:0}:undefined};
     if(n==='pmap'){if(!pvOn)return{ok:false,error:'unknown command'};C.pmap++;const L=JSON.parse(o.list),H=new Map();
       for(const e of L){let k;if(e.k==='gain')k='@master|gain';else if(e.k==='vol'||e.k==='pan')k=e.n+'|'+e.k;else if(e.k==='send')k=e.n+'|send|'+e.from;
         else if(e.k==='fx')k=e.n+'|fx|'+e.i+'|'+e.key;else if(e.k==='inst')k=e.n+'|inst|'+e.key;H.set(e.h,k)}
       tab={gen:+o.gen,H};C.gens.push(+o.gen);return{ok:true,gen:+o.gen,handles:H.size,resolved:H.size,missing:[]}}
     if(n==='params'){C.lastPar=performance.now();await sl(RT);C.params++;const L=JSON.parse(o.list);
       for(const e of L){if(e.k==='vol'||e.k==='pan'||e.k==='gain'){M[e.n+'|'+e.k]=e.v;C.parVals++}else if(e.k==='send'){M[e.n+'|send|'+e.from]=e.v;C.parVals++}
         else if(e.k==='fx'||e.k==='inst'){const pre=e.k==='fx'?e.n+'|fx|'+e.i:e.n+'|inst';for(const x in e.p){M[pre+'|'+x]=e.p[x];C.parVals++}}}
       return{ok:true,seq:o.seq}}
     if(n==='auto')return{ok:true,lanes:0,missing:[]};
     return{ok:true}}};
 window.audiolabDesktop=Object.assign({},window.audiolabDesktop||{},{nativeEngine:A});
 /* page values vs the model */
 const cmp=()=>{const P=flatP(nbVals(nbScene(true).scene));let bad=0,n=0;const ex=[];for(const k in P){n++;const a=P[k],b=M[k];const same=typeof a==='number'&&typeof b==='number'?Math.abs(a-b)<=1e-9*Math.max(1,Math.abs(a)):JSON.stringify(a)===JSON.stringify(b);
   if(!same){bad++;if(ex.length<6)ex.push([k,a,b])}}return{n,bad,ex}};
 out.dflt={veNb:UI.veNb!==false,veGest:UI.veGest!==false&&UI.veGest!==undefined?UI.veGest:UI.veGest,veEvt:UI.veEvt};
 out.dfltOn=veNbOn();
 ensureCtx();await nbSet(true);NBE.st=await A.cmd('status');{const dl=performance.now()+4000;while(!veNbLive()&&performance.now()<dl)await sl(50)}await sl(300);
 out.start={proj:C.proj,pmap:C.pmap,live:veNbLive(),handles:VE4.h.size,cmp:cmp()};
 /* timing of one knob-send run (the light scene + values) on this song */
 const inner=VE4.inner;let runs=0,ms=0,mx=0;VE4.inner=function(){const t0=performance.now();try{return inner.apply(this,arguments)}finally{const d=performance.now()-t0;runs++;ms+=d;if(d>mx)mx=d}};
 const tr=S.tracks.find(t=>t.kind!=='master'&&t.kind!=='return'&&PAREG.has('t:'+t.id+':vol'))||S.tracks[0];
 const pidV='t:'+tr.id+':vol';
 /* one drag of 40 steps through the hand path; latency = set to the pretend engine's message */
 const drag=async(pid,src)=>{const lat=[];for(let i=0;i<40;i++){const n=.3+.4*(i%20)/20;const t0=performance.now();const lp=C.lastPv,lq=C.lastPar;VE_HOOKS.set(pid,n,src||'user');
     const dl=performance.now()+300;while(C.lastPv===lp&&C.lastPar===lq&&performance.now()<dl)await sl(0);lat.push((C.lastPv!==lp?C.lastPv:C.lastPar)-t0);await sl(16)}
   lat.sort((a,b)=>a-b);return{med:lat[20],max:lat[39]}};
 veStat(true);let c0=Object.assign({},C);
 out.on=await drag(pidV);await sl(400);out.on.cmp=cmp();out.on.pv=C.pv-c0.pv;out.on.params=C.params-c0.params;out.on.stat=veStat().ve4;
 out.on.run={runs,avg:runs?ms/runs:0,max:mx};runs=0;ms=0;mx=0;
 /* the old path */
 UI.veNb=false;await sl(300);veStat(true);c0=Object.assign({},C);
 out.off=await drag(pidV);await sl(400);out.off.cmp=cmp();out.off.pv=C.pv-c0.pv;out.off.params=C.params-c0.params;out.off.old=veStat().ve4.old;
 out.off.run={runs,avg:runs?ms/runs:0,max:mx};runs=0;ms=0;mx=0;
 UI.veNb=true;await sl(400);
 /* a program set with no changed(): an effect knob (as a modulator writes it) */
 let pidF=null;for(const t of S.tracks){for(const f of t.fx||[]){const pre='f:'+t.id+':'+f.id+':';for(const k of PAREG.keys())if(k.startsWith(pre)){const e=PAREG.get(k);if(e&&e.spec&&typeof e.get()==='number'){pidF=k;break}}if(pidF)break}if(pidF)break}
 veStat(true);c0=Object.assign({},C);
 {const e=PAREG.get(pidF),n0=e.spec.n(e.get());const t0=performance.now();e.set(e.spec.v(n0>.5?n0-.2:n0+.2));const dl=performance.now()+400;while(C.pv===c0.pv&&performance.now()<dl)await sl(0);out.prog={pid:pidF,lat:(C.pv!==c0.pv?C.lastPv:performance.now())-t0,pv:C.pv-c0.pv,params:C.params-c0.params}}
 await sl(500);out.prog.cmp=cmp();out.prog.stat=veStat().ve4;
 /* mute and solo: volumes */
 veStat(true);c0=Object.assign({},C);tr.mute=!tr.mute;changed(false);await sl(100);out.mute={pv:C.pv-c0.pv,params:C.params-c0.params,cmp:cmp()};tr.mute=!tr.mute;changed(false);await sl(100);
 const t2=S.tracks.find(t=>t!==tr&&t.kind!=='master'&&t.kind!=='return');t2.solo=true;changed(false);await sl(100);out.solo={pv:C.pv-c0.pv,params:C.params-c0.params,cmp:cmp()};t2.solo=false;changed(false);await sl(300);
 /* with value versus edit on (VE1): the held values go through onValue 'nb' */
 const g0=UI.veGest;UI.veGest=true;veStat(true);c0=Object.assign({},C);out.gest=await drag(pidV);await sl(1300);out.gest.cmp=cmp();out.gest.pv=C.pv-c0.pv;out.gest.params=C.params-c0.params;out.gest.stat=veStat().ve4;out.gest.ve1=veStat().ve1;UI.veGest=g0;
 /* playing (automation, modulators, the meters): the cross-check stays at zero */
 veStat(true);c0=Object.assign({},C);pos=0;try{toggle()}catch(e){}await sl(4000);out.play={on:!!play.on,stat:veStat().ve4,pv:C.pv-c0.pv,params:C.params-c0.params};try{if(play.on)toggle()}catch(e){}await sl(600);out.play.cmp=cmp();
 /* a write round every signal: the 200 ms check finds it, counts it and sends it */
 veStat(true);c0=Object.assign({},C);t2.pan=t2.pan>0?-0.31:0.31;await sl(1400);out.round={stat:veStat().ve4,pv:C.pv-c0.pv,cmp:cmp()};
 /* a structure change: a new project send, a new handle table, values on the new generation */
 veStat(true);c0=Object.assign({},C);const gb=VE4.gen;const t3=S.tracks.find(t=>(t.fx||[]).length>1);if(t3){t3.fx.reverse();changed(true)}await sl(2600);
 out.struct={had:!!t3,proj:C.proj-c0.proj,pmap:C.pmap-c0.pmap,gen0:gb,gen:VE4.gen,live:veNbLive()};
 c0=Object.assign({},C);out.struct.drag=await drag(pidV);await sl(400);out.struct.cmp=cmp();out.struct.pv=C.pv-c0.pv;out.struct.stale=C.stale-c0.stale;out.struct.params=C.params-c0.params;
 if(t3){t3.fx.reverse();changed(true);await sl(2600)}
 /* an engine without 'pv' (older than 1.42): the old path */
 pvOn=false;NBE.st=await A.cmd('status');veStat(true);c0=Object.assign({},C);out.oldEng=await drag(pidV);await sl(400);out.oldEng.cmp=cmp();out.oldEng.pv=C.pv-c0.pv;out.oldEng.params=C.params-c0.params;out.oldEng.active=veNbActive();out.oldEng.old=veStat().ve4.old;
 pvOn=true;NBE.st=await A.cmd('status');
 out.totals=C;out.final=veStat().ve4;
 VE4.inner=inner;try{await nbSet(false)}catch(e){}
 return out}
