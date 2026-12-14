/* ===== task VE4 (Ilja, 14 Dec 2026: "one consolidated engine", "fully integrated, no half-baked stuff"; the value engine, docs/perf/value-engine-design.md section 4 row VE4, notes in docs/perf/value-engine-ve4.md) =====
   The page sends values to 421Thalamus by handle (alengine 1.42, task VE3's parameter table), fire and forget, in the same frame.
   HANDLES   after every project send (and only then) every value the engine can take by handle gets one: a track's volume and pan, a send,
             the master, every number knob of every effect (also the master chain) and of every instrument. The list comes from the values
             the project send itself just sent (NBP.vals: the same nbScene/nbVals with all their lanes' wrappers, so racks, VCA, fair compare
             and the rest are in it), goes once as 'pmap' (VE_HOOKS.pv.map), and the handles the engine could not resolve stay on 'params'.
   VALUES    whatever asks the knob send to run (changed(), the held value of a gesture: VE1's onValue 'nb', a parameter set from a program:
             modulators, macros; a lane calling nbKnobs) now asks once and the send runs once per task, in a microtask (pointer input
             already comes once a frame). It builds the same light scene and the same values as before (nbKnobs, with task PW 4b's mask
             of the lanes 421Thalamus plays itself), but what changed goes as 'pv' (h, base, raw), no answer, no waiting for the previous
             one: before it was a 'params' round trip, one in flight, and the next value waited for it (or for the 25 ms check). Mute, solo
             and VCA changes are volume values like any other (the scene's volume already carries them). Values with no handle (a key an
             effect did not have at the project send, text and on/off settings) still go as 'params', in order.
   CHECK     the old 25 ms knob check (NBE.knobT) becomes the counted cross-check: every 200 ms it runs the old path once; a value it still
             finds changed went round every signal (veStat().ve4.miss, missIds; VE_HOOKS.cross('ve4.miss')) and is sent at once anyway.
             The same for the once-a-second project check (nbSend with the same structure): what it still finds is counted as miss too.
   HOLD      VE1's gesture begin and end go to the engine as 'ph' (stored there; task VE7's value law reads it).
   FALLBACK  an older engine or shell (no "pv" in status, no channel), the album player, UI.vePv=false or UI.veNb=false: the old path
             exactly (nbKnobs every 25 ms through task PW 4a's gate, 'params' round trips).
   SWITCH    ON by default (Ilja's 14 Dec rule; cross-checked by tools/edits/ve4/ve4_test.py). UI.veNb=false is the emergency fallback only. */
const VE4={gen:0,loads:-1,sk:null,ok:false,busy:false,tried:'',want:0,wantT:0,remaps:0,h:new Map(),pid:[],byPid:new Map(),T:0,tk:0,tc:0,soon:false,t0:0,
  force:false,k:false,fast:false,chk:false,inner:null,missIds:[],parKeys:[],
  n:{req:0,flush:0,pv:0,pvVals:0,par:0,maps:0,mapFail:0,handles:0,missing:0,newKeys:0,nobase:0,chk:0,chkSkip:0,miss:0,holds:0,old:0,err:0,latN:0,latSum:0,latMax:0}};
function veNbOn(){try{return UI.veNb!==false}catch(e){return false}}
function veNbAlbum(){try{return typeof NPAL!=='undefined'&&!!NPAL.pl}catch(e){return false}}
/* the new path may run (the engine and shell know 'pv'); the transport is 'pv' only once the handle table of this very project is in */
function veNbActive(){try{return veNbOn()&&!!(window.VE_HOOKS&&VE_HOOKS.pv&&VE_HOOKS.pv.on())&&!veNbAlbum()}catch(e){return false}}
function veNbLive(){return VE4.ok&&VE4.loads===NBE.loads&&VE4.sk===NBP.skLite&&veNbActive()}
/* the parameter id behind an instrument's number key (for the 'base' the engine keeps for task VE7) */
function veNbInstPid(n,key){const a='i:'+n+':'+key;if(PAREG.has(a))return a;const p='c:'+n+':',z=':'+key;
  for(const id of PAREG.keys())if(id.startsWith(p)&&id.endsWith(z)){const s=id.split(':');if(s.length===4&&NBA_INST.has(s[2]))return id}return null}
function veNbBase(h){const p=VE4.pid[h];const e=p?PAREG.get(p):null;if(!e||!e.spec||typeof e.get!=='function'){VE4.n.nobase++;return 0}
  try{const n=+e.spec.n(e.get());return n>0?(n<1?n:1):0}catch(er){VE4.n.nobase++;return 0}}
/* the handle table from the values the project send just sent: one 'pmap', answered with what did not resolve */
function veNbMap(){const V=NBP.vals||{},gen=++VE4.gen,loads=NBE.loads,sk=NBP.skLite,list=[],H=new Map(),pid=[],byPid=new Map();let h=0,sc=null;
  try{sc=nbScene(true).scene}catch(e){}
  const fxId=(n,i)=>{try{const L=n==='@master'?sc.masterFx:(sc.nodes.find(x=>String(x.id)===n)||{}).fx;const f=L&&L[i];return f&&f.id!=null?String(f.id):null}catch(e){return null}};
  const add=(key,o,p)=>{if(h>65535)return;o.h=h;H.set(key,h);pid[h]=p||null;if(p){let a=byPid.get(p);if(!a)byPid.set(p,a=[]);a.push(h)}list.push(o);h++};
  for(const k in V){const a=k.split('|'),n=a[0],w=a[1];
    if(w==='gain')add(k,{n:'@master',k:'gain'},'m:master');
    else if(w==='vol'||w==='pan')add(k,{n,k:w},'t:'+n+':'+w);
    else if(w==='send')add(k,{n,k:'send',from:a[2]},'t:'+a[2]+':sd-'+n);
    else if(w==='fx'||w==='inst'){let p;try{p=JSON.parse(V[k])}catch(e){continue}if(!p||typeof p!=='object')continue;const i=+a[2],fid=w==='fx'&&n!=='@master'?fxId(n,i):null;
      for(const x in p){const v=p[x];if(typeof v!=='number'||!isFinite(v)||x.includes('|'))continue;
        if(w==='fx')add(k+'|'+x,{n,k:'fx',i,key:x},fid?'f:'+n+':'+fid+':'+x:null);else add(k+'|'+x,{n,k:'inst',key:x},veNbInstPid(n,x))}}}
  VE4.busy=true;VE4.tried=loads+'|'+sk.length+'|'+VE4.want;VE4.want=0;
  return Promise.resolve(VE_HOOKS.pv.map(gen,list)).then(r=>{
    if(gen!==VE4.gen)return;
    if(r&&r.ok&&+r.gen===gen){for(const m of r.missing||[]){for(const[k,x]of H)if(x===m){H.delete(k);break}}
      VE4.h=H;VE4.pid=pid;VE4.byPid=byPid;VE4.ok=true;VE4.loads=loads;VE4.sk=sk;VE4.n.maps++;VE4.n.handles=H.size;VE4.n.missing=(r.missing||[]).length}
    else{VE4.ok=false;VE4.n.mapFail++;if(r&&r.reload)VE4.tried='reload|'+loads}}).catch(()=>{VE4.n.mapFail++}).finally(()=>{VE4.busy=false})}
function veNbMapSoon(){try{if(VE4.busy||!veNbActive()||!NBE.on||!NBE.ready||!NBP.skLite||!NBE.loads)return;
  const cur=VE4.ok&&VE4.loads===NBE.loads&&VE4.sk===NBP.skLite;if(cur&&!VE4.want)return;
  if(VE4.tried==='reload|'+NBE.loads)return;   /* the engine wants a new project before more maps */
  if(!cur&&VE4.tried===NBE.loads+'|'+NBP.skLite.length+'|0'&&!VE4.ok)return;   /* this project's map failed once: params until the next send */
  if(cur){const now=performance.now();if(now-VE4.wantT<1000||VE4.remaps>=20)return;VE4.wantT=now;VE4.remaps++}else VE4.remaps=0;
  veNbMap()}catch(e){VE4.n.err++}}
/* one request: the send runs once, in a microtask */
function veNbSoon(){VE4.n.req++;if(VE4.soon)return;VE4.soon=true;VE4.t0=performance.now();queueMicrotask(veNbFlush)}
function veNbFlush(){VE4.soon=false;if(!NBE.on||!NBE.ready)return;VE4.n.flush++;VE4.force=true;try{VE4.inner()}catch(e){VE4.n.err++;console.error('task VE4',e)}finally{VE4.force=false;VE4.k=false}}
/* the timer of the old 25 ms check: the old path when the new one cannot run, else the 200 ms cross-check */
function veNbTimer(){if(!veNbActive()){VE4.n.old++;return VE4.inner()}const now=performance.now();if(now-VE4.tc<200)return;VE4.tc=now;VE4.tk++;veNbMapSoon();
  if(VE4.soon||NBP.busy||!NBE.on||!NBE.ready){VE4.n.chkSkip++;return}VE4.n.chk++;VE4.chk=true;VE4.force=true;
  try{VE4.inner()}catch(e){VE4.n.err++}finally{VE4.chk=false;VE4.force=false;VE4.k=false}}
/* which values still took 'params' (the last 12 keys, for the notes and the next tasks) */
function veNbWhy(k){const L=VE4.parKeys;if(L.length<12&&!L.includes(k))L.push(k)}
/* the values that changed: by handle as 'pv', the rest through the old 'params' (in order) */
function veNbSend(P,orig,self,args){const V=NBP.vals,H=VE4.h,e=[],up=[],ids=VE4.chk||(!VE4.force&&!VE4.soon&&!NBP.busy)?[]:null;let rest=false;
  for(const k in P){const a=P[k],b=V[k];if(a===b)continue;const w=k.split('|')[1];
    if(w==='fx'||w==='inst'){let x,y;try{x=JSON.parse(a);y=b===undefined?null:JSON.parse(b)}catch(er){rest=true;continue}
      if(!y||!x||typeof x!=='object'){rest=true;if(ids)ids.push(k);continue}const d=[];let ok=true;
      for(const q in x){const v=x[q];if(v===y[q]||(v&&typeof v==='object'&&JSON.stringify(v)===JSON.stringify(y[q])))continue;const h=H.get(k+'|'+q);if(h===undefined||typeof v!=='number'||!isFinite(v)){ok=false;veNbWhy(k+'|'+q);if(h===undefined&&typeof v==='number')VE4.n.newKeys++,VE4.want=1;break}d.push(h,v)}
      if(!ok){rest=true;if(ids)ids.push(k);continue}for(let i=0;i<d.length;i+=2)e.push(d[i],0,d[i+1]);up.push(k);if(ids)ids.push(k)}
    else{const h=H.get(k);let v;try{v=JSON.parse(a)}catch(er){v=null}if(h===undefined||typeof v!=='number'||!isFinite(v)){rest=true;veNbWhy(k);if(ids)ids.push(k);continue}e.push(h,0,v);up.push(k);if(ids)ids.push(k)}}
  /* the once-a-second project check also sends the lanes 421Thalamus plays itself (PW 4b masks them only in the knob check): not a miss */
  if(ids&&ids.length&&!VE4.chk)try{if(pwauOn()&&PWAU.keys.size){const L=ids.filter(k=>!PWAU.keys.has(k));ids.length=0;ids.push(...L)}}catch(er){}
  if(ids&&ids.length){VE4.n.miss+=ids.length;for(const k of ids)if(VE4.missIds.length<12&&!VE4.missIds.includes(k))VE4.missIds.push(k)}
  if(ids)try{if(VE_HOOKS.cross)VE_HOOKS.cross('ve4.miss',!(ids&&ids.length),ids&&ids[0])}catch(er){}
  if(e.length){for(let i=0;i<e.length;i+=3)e[i+1]=veNbBase(e[i]);
    if(VE_HOOKS.pv.send(VE4.gen,e)){for(const k of up)V[k]=P[k];VE4.n.pv++;VE4.n.pvVals+=e.length/3;
      if(VE4.fast&&!VE4.chk&&VE4.t0){const l=performance.now()-VE4.t0;VE4.n.latN++;VE4.n.latSum+=l;if(l>VE4.n.latMax)VE4.n.latMax=l;VE4.t0=0}
      try{NBE.lastPv={gen:VE4.gen,at:performance.now(),n:e.length/3}}catch(er){}}
    else rest=true}
  if(VE4.want)veNbMapSoon();
  if(!rest)return Promise.resolve(true);VE4.n.par++;
  return VE4.fast?nbRun(()=>orig.apply(self,args)):orig.apply(self,args)}
/* wrappers (outermost: this block is the last of the main script) */
{const _np=nbParams;nbParams=function(P){if(!veNbLive()){try{veNbMapSoon()}catch(e){}if(VE4.fast){const a=arguments,t=this;return nbRun(()=>_np.apply(t,a))}return _np.apply(this,arguments)}try{return veNbSend(P,_np,this,arguments)}catch(e){VE4.n.err++;console.error('task VE4',e);return _np.apply(this,arguments)}}}
/* the knob send (base nbKnobs) hands its 'params' to nbRun's queue; a VE4 run takes it at once instead (no wait behind round trips): armed by the gate, right before the base */
{const _r=nbRun;nbRun=function(f){if(VE4.k&&VE4.force&&NBP.busy){VE4.k=false;VE4.fast=true;let p;try{p=f()}catch(e){p=Promise.reject(e)}finally{VE4.fast=false}
  return Promise.resolve(p).catch(e=>console.warn('421Thalamus',e))}return _r.apply(this,arguments)}}
/* task PW 4a's gate: a VE4 run always passes (it was asked for), with the gate's own bookkeeping, so PW 4b's mask behaves as before */
{const _g=pwKnobGate;pwKnobGate=function(){if(VE4.force){if(PWKN.gen!==PWKN.seen){PWKN.seen=PWKN.gen;PWKN.hot=performance.now()+400}VE4.k=true;return true}return _g.apply(this,arguments)}}
{const _nk=nbKnobs;VE4.inner=_nk;nbKnobs=function(){if(!veNbActive())return _nk.apply(this,arguments);veNbSoon()}}
/* a project send: the handle table of the new project */
{const _s=nbSend;nbSend=function(){const p=_s.apply(this,arguments);try{return Promise.resolve(p).then(r=>{veNbMapSoon();return r})}catch(e){return p}}}
/* the 25 ms knob check timer: the same rate, through veNbTimer (old path, or the 200 ms cross-check) */
{const _ns=nbSet;nbSet=async function(){const r=await _ns.apply(this,arguments);try{if(NBE.on&&NBE.knobT&&NBE.knobT!==VE4.T){clearInterval(NBE.knobT);NBE.knobT=VE4.T=setInterval(veNbTimer,25)}}catch(e){}return r}}
/* VE1's events (after the script: the order of the VE blocks does not matter) */
queueMicrotask(()=>{try{const H=window.VE_HOOKS;if(!H)return;
  if(Array.isArray(H.onValue)){const i=H.onValue.findIndex(o=>o&&o.k==='nb'),o={k:'nb',f(){PWKN.gen++;if(NBE.on&&NBE.ready){if(veNbActive())veNbSoon();else queueMicrotask(nbKnobs)}}};if(i>=0)H.onValue[i]=o;else H.onValue.push(o)}
  if(typeof H.sub==='function'){
    /* a program set (modulators, macros, the Assistant, other lanes): the knob send runs now, not at the next check. The lanes 421Thalamus plays itself are not sent (PW 4b). */
    H.sub('set',(rec,src)=>{try{if(!NBE.on||!NBE.ready||!veNbActive())return;if(src==='prog'&&typeof PWAU!=='undefined'&&PWAU.ids&&PWAU.ids.has(rec.pid)&&pwauOn())return;veNbSoon()}catch(e){VE4.n.err++}});
    H.sub('touch',(rec,on)=>{try{if(!veNbLive())return;const L=VE4.byPid.get(rec.pid);if(L)for(const h of L)if(H.pv.hold(VE4.gen,h,on))VE4.n.holds++}catch(e){VE4.n.err++}})}
  H.stat=Array.isArray(H.stat)?H.stat:[];H.resets=Array.isArray(H.resets)?H.resets:[];
  H.stat.push(()=>{const n=VE4.n;let eng=null;try{eng=NBE.st&&NBE.st.pv||null}catch(e){}
    return{ve4:Object.assign({on:veNbOn(),active:veNbActive(),live:veNbLive(),gen:VE4.gen,missIds:VE4.missIds.slice(),parKeys:VE4.parKeys.slice(),latAvg:n.latN?n.latSum/n.latN:0,engine:eng},n)}});
  H.resets.push(()=>{for(const k in VE4.n)if(k!=='handles'&&k!=='missing')VE4.n[k]=0;VE4.missIds=[];VE4.parKeys=[]});
  H.nb={live:veNbLive,active:veNbActive,map:veNbMap,soon:veNbSoon,state:()=>({gen:VE4.gen,loads:VE4.loads,ok:VE4.ok,handles:VE4.h.size})}}catch(e){console.error('task VE4 hooks',e)}});
/* ===== end of task VE4 ===== */
