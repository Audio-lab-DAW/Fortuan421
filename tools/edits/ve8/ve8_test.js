// for: task VE8
/* task VE8 test body, run in the page by ve8_test.py (AudioLab.run). A pretend 421Thalamus (alengine 1.46 protocol: project, pmap, pv,
   pvsub, status with "pvr") answers the page; meter lines with "pv" are handed to nbMIn as the shell's port would. Checks: the page asks
   for the report after the handle table, values reach VE_HOOKS.rep by parameter id, subscribers get them, stale and unknown handles are
   counted and never shown, the switch turns the engine's report off, an older engine is never asked. */
async()=>{const out={};const sl=ms=>new Promise(r=>setTimeout(r,ms));
 const C={pmap:0,sub:[],proj:0};let pvr=true;
 const A={on:()=>()=>{},start:async()=>({ok:true}),stop:async()=>({ok:true}),
   project:async()=>{C.proj++;return{ok:true,skipped:[]}},pv(){},
   cmd:async(n,o)=>{o=o||{};
     if(n==='status')return{ok:true,rate:48000,buffer:128,pv:{gen:0},pg:{on:false},pvr:pvr?{sub:false}:undefined};
     if(n==='pmap'){C.pmap++;const L=JSON.parse(o.list);return{ok:true,gen:+o.gen,handles:L.length,resolved:L.length,missing:[]}}
     if(n==='pvsub'){C.sub.push({on:!!o.on,all:!!o.all});return{ok:true,sub:!!o.on}}
     if(n==='params')return{ok:true,seq:o.seq};
     return{ok:true}}};
 window.audiolabDesktop=Object.assign({},window.audiolabDesktop||{},{nativeEngine:A});
 out.dflt=vePvrOn===undefined?null:(UI.vePvr!==false);
 ensureCtx();await nbSet(true);NBE.st=await A.cmd('status');{const dl=performance.now()+4000;while(!veNbLive()&&performance.now()<dl)await sl(50)}await sl(300);
 out.start={pmap:C.pmap,live:veNbLive(),handles:VE4.h.size,sub:C.sub.slice(),on:vePvrOn()};
 const hs=[];for(let h=0;h<VE4.pid.length&&hs.length<200;h++)if(VE4.pid[h]&&VE4.h.size)hs.push(h);
 const line=(gen,pairs,f)=>({ev:'meters',g:0,sr:48000,n:0,playing:true,t:[],m:[0,0,0,0,0,0,0,-70,-70],s:'',pv:[gen].concat(pairs),pvf:f});
 let got=[];let un=VE_HOOKS.rep.sub((a,f)=>{got.push([a.length/2,f])});
 veStat(true);
 const pairs=[];hs.forEach((h,i)=>pairs.push(h,(i*37)%4096));
 const t0=performance.now();nbMIn(line(VE4.gen,pairs,48000));const dt=performance.now()-t0;
 let rep=0;{const L=line(VE4.gen,pairs,48000);for(let i=0;i<3;i++)vePvrIn(L);const t1=performance.now();for(let i=0;i<30;i++){L.pv=[VE4.gen].concat(pairs);vePvrIn(L)}rep=(performance.now()-t1)/30}
 let okv=0,badv=0;hs.forEach((h,i)=>{const v=VE_HOOKS.rep.get(VE4.pid[h]);if(v!=null&&Math.abs(v-((i*37)%4096)/4095)<1e-9)okv++;else badv++});
 out.vals={n:hs.length,ok:okv,bad:badv,ms:dt,rep,subs:got.slice(),frame:VE_HOOKS.rep.frame(),stat:veStat().ve8};
 /* a stale generation and an unknown handle */
 got=[];nbMIn(line(VE4.gen+5,[hs[0],100],1));nbMIn(line(VE4.gen,[65000,100,hs[0],4095],2));
 out.bad={stat:veStat().ve8.page,v0:VE_HOOKS.rep.get(VE4.pid[hs[0]]),subs:got.slice()};
 /* a new table: the report is asked again, with all */
 const s0=C.sub.length;await VE_HOOKS.pv.map(VE4.gen+1,[]);await sl(50);out.remap={sub:C.sub.slice(s0),cleared:VE_HOOKS.rep.all().size};
 /* the switch */
 UI.vePvr=false;const s1=C.sub.length;nbMIn(line(VE4.gen,[hs[0],10],3));await sl(30);out.off={sub:C.sub.slice(s1),on:vePvrOn()};UI.vePvr=true;
 /* an older engine (no "pvr"): never asked */
 pvr=false;NBE.st=await A.cmd('status');const s2=C.sub.length;await VE_HOOKS.pv.map(VE4.gen+2,[]);await sl(50);out.old={sub:C.sub.slice(s2),can:vePvrCan()};
 un();out.final=veStat().ve8;return out}
