/* the worklets: 'al-fila' plays notes (the pooled voice engine's messages, as al-fm6: {P,id,sw}, {n:[[when,dur,hz,vel,id,tag,pitch]]},
   {off:[tag,fast]}, {x}, {live}, {die}); 'al-fila-fx' is the effect (Mode Effect: the input rings the string at Key note). Both skip
   the maths once nothing has sounded for 0.25 s (an effect: 3 s of silent input), so an idle Filament costs nothing. */
function fweProc(T){const C=fweCore(T),SR=sampleRate;
 const rep=(e,o,n)=>{o.set(e.drV);if(!n)o[5]=0;return o};
 class Fila extends AudioWorkletProcessor{
  constructor(o){super();this.e=new C.Engine(SR);this.pp=new Map();this.pid=-1;this.pend=[];this.tg=new Map();this.live=0;this.dead=0;this.q=0;this.pc=0;this.had=0;this.zz=new Float32Array(128);
   this.port.onmessage=e=>this.apply(e.data);const po=(o&&o.processorOptions)||{};for(const d of(po.msgs||[]))this.apply(d)}
  apply(d){if(!d)return;
   if(d.P){this.pp.set(d.id,d.P);if(this.pp.size>64)this.pp.delete(this.pp.keys().next().value);if(d.sw||this.pid<0){this.e.set(d.P);this.pid=d.id}}
   if(d.n)for(const q of d.n){const s=Math.round(q[0]*SR),p=Math.round(q[6]!=null?q[6]:69+12*Math.log2(q[2]/440)),tg=q[5]||0;
    this.pend.push([s,1,p,q[3],tg,q[4]]);this.pend.push([s+Math.max(1,Math.round(q[1]*SR)),0,p,0,tg,0])}
   if(d.off){const tg=d.off[0];let on=false;for(let k=this.pend.length-1;k>=0;k--){const x=this.pend[k];if(x[4]===tg){if(x[1]===1)on=true;this.pend.splice(k,1)}}
    if(!on&&this.tg.has(tg)){this.e.noteOff(this.tg.get(tg));this.tg.delete(tg)}}
   if(d.x){this.pend.length=0;this.tg.clear();this.e.allOff()}
   if(d.live)this.live=1;if(d.die){this.dead=1;this.pend.length=0}}
  fire(x){if(x[1]){if(x[5]!==this.pid&&this.pp.has(x[5])){this.e.set(this.pp.get(x[5]));this.pid=x[5]}if(x[4])this.tg.set(x[4],x[2]);this.e.noteOn(x[2],x[3])}
   else{if(x[4])this.tg.delete(x[4]);this.e.noteOff(x[2])}}
  process(ins,outs){const out=outs[0],L=out[0],R=out[1]||(this.zz.length>=L.length?this.zz:(this.zz=new Float32Array(L.length))),N=L.length,f0=currentFrame,e=this.e;if(this.dead)return true;
   let due=null;const pd=this.pend;if(pd.length){for(let k=pd.length-1;k>=0;k--)if(pd[k][0]<f0+N){(due||(due=[])).push(pd[k]);pd.splice(k,1)}if(due&&due.length>1)due.sort((a,b)=>a[0]-b[0]||a[1]-b[1])}
   if(!due&&this.q>SR*.25){L.fill(0);R.fill(0);return true}
   let done=0;if(due)for(const x of due){const off=Math.max(0,Math.min(N,x[0]-f0));if(off>done){e.render(L,R,off-done,null,done);done=off}this.fire(x)}
   if(done<N)e.render(L,R,N-done,null,done);
   const nv=e.voices();if(nv||due)this.q=0;else{let pk=0;for(let i=0;i<N;i++){const a=Math.abs(L[i])+Math.abs(R[i]);if(a>pk)pk=a}if(pk<1e-7){this.q+=N;if(this.q>SR*.25)e.quiet()}else this.q=0}
   if(this.live){this.pc+=N;if(this.pc>=SR/30){this.pc=0;if(nv||this.had){this.had=nv?1:0;this.port.postMessage({fr:rep(e,new Float32Array(64),nv)})}}}
   return true}}
 registerProcessor('al-fila',Fila);
 class FilaFx extends AudioWorkletProcessor{
  constructor(o){super();this.e=new C.Engine(SR);const po=(o&&o.processorOptions)||{};this.set(po.p);this.m=new Float32Array(128);this.q=0;this.pc=0;this.had=0;
   this.port.onmessage=e=>{const d=e.data||{};if(d.p)this.set(d.p)}}
  set(p){this.e.set(Object.assign({},p||{},{mode:'Effect'}))}
  process(ins,outs){const i=ins[0]||[],o=outs[0];if(!o||!o[0])return true;const N=o[0].length,L=o[0],R=o[1]||o[0];if(this.m.length<N)this.m=new Float32Array(N);const m=this.m,a=i[0],b=i[1]||i[0];
   let sil=true;if(a){for(let k=0;k<N;k++){const v=(a[k]+b[k])*.5;m[k]=v;if(v!==0)sil=false}}else m.fill(0,0,N);
   if(sil){this.q+=N;if(this.q>SR*3){if(this.q-N<=SR*3)this.e.quiet();L.fill(0);if(R!==L)R.fill(0);return true}}else this.q=0;
   this.e.render(L,R,N,m,0);
   this.pc+=N;if(this.pc>=SR/30){this.pc=0;let pk=0;for(let k=0;k<N;k++){const v=Math.abs(L[k]);if(v>pk)pk=v}const on=pk>1e-5?1:0;if(on||this.had){this.had=on;this.port.postMessage({fr:rep(this.e,new Float32Array(64),on)})}}
   return true}}
 registerProcessor('al-fila-fx',FilaFx)}
function fweWL(){return '\n/* ===== task FWE: Filament in the web engine (fila.cpp line for line) ===== */\n'+fweCore.toString()+'\n('+fweProc.toString()+')(new Float32Array('+JSON.stringify(Array.from(FWE_ATAB))+'));\n'}
{const _w=sndWL;sndWL=function(){return _w()+fweWL()}}
/* ---------- main thread ---------- */
/* off switch: UI.fweOn=false brings back the old silent web engine (Filament then plays in 421Thalamus only) */
function fweOn(){return!(typeof UI==='object'&&UI&&UI.fweOn===false)}
function fweIs(ty){return ty==='fila'&&fweOn()}
function fweOK(I){return!!I&&I.preset==='fila'&&fweOn()}
const FWES=new WeakMap(),FWEK=Object.keys(PHYFR.p).concat(PHYFR.sel.map(s=>s[0]));
/* the knobs and choices the engine reads, nothing else of the track */
function fwePar(I){const o={};for(const k of FWEK){const v=I[k];if(typeof v==='number'||typeof v==='string'||typeof v==='boolean')o[k]=v}return o}
function fweSendP(st,I,c){const P=fwePar(I),sig=JSON.stringify(P);if(sig!==st.sig){st.sig=sig;st.pid=st.nid++;pvSend(st,{P,id:st.pid,sw:c===ctx?1:0})}return st.pid}
/* the picture: the worklet's report (the same 64 numbers as 421Thalamus's 'di') into the same place the engine's goes */
function fweRep(I,a){try{const t=S.tracks.find(x=>x.inst===I);if(!t)return;const id=String(t.id),v=phyConv('fila',a,id);if(!v){PHYI.st.delete(id);return}
  const s=PHYI.st.get(id)||{v:new Float32Array(38),seq:0,at:0};s.v.set(v);s.seq++;s.at=PHYI.last=performance.now();PHYI.st.set(id,s)}catch(e){}}
function fwePlay(c,I,ch,p,w,dur,v,tag){const key=ch.triv?ch.dest:ch.in,st=pvState(c,key,'al-fila',FWES),id=fweSendP(st,I,c);if(!id)return null;
 if(c===ctx){st.I=I;if(!st.hk){st.hk=1;pvSend(st,{live:1});const hook=n=>{if(st.node)st.node.port.onmessage=e=>{if(e.data&&e.data.fr)fweRep(st.I,e.data.fr)};else if(n<200)setTimeout(()=>hook(n+1),50)};hook(0)}}
 if(!st.nb){st.nb=[];if(c===ctx)queueMicrotask(()=>pvFlush(st))}st.nb.push([w,Math.max(.005,dur),440*Math.pow(2,(p-69)/12),Math.max(0,Math.min(1.5,v)),id,tag||0,p]);
 if(c===ctx){reg(c,st.stub||(st.stub={stop(){st.nb=null;pvSend(st,{x:1})},onended:null}));if(!ch.triv&&!st.tmo)st.tmo=setTimeout(()=>pvDrop(c,st),Math.max(0,(ch.end-c.currentTime)*1000)+20000)}
 try{hitMark(c,I,w,p,tag?.3:dur)}catch(e){}return st}
function fwePush(I){if(!ctx)return;const m=FWES.get(ctx);if(!m)return;for(const st of m.values())if(st.I===I)fweSendP(st,I,ctx)}
{const _s=synth0;synth0=function(c,I,dest,p,w,dur,v){if(fweOK(I)&&!phyNative()){if(c===ctx||c._wl){if(PVCH&&!CAPTS)fwePlay(c,I,PVCH,p,w,dur,v);else fwePlay(c,I,{triv:false,dest,in:dest,end:w+dur+9},p,w,dur,v,0)}return}return _s.apply(this,arguments)}}
{const _v=voiceOn;voiceOn=function(t,p,v){if(t&&fweOK(t.inst)&&!(typeof nbLiveOk==='function'&&nbLiveOk(t))&&!phyNative()){ensureCtx();if(ctx.state!=='running')ctx.resume();let N=NODES.get(t.id);if(!N){syncGraph();N=NODES.get(t.id)}if(!N)return null;
  const tag=PVTAG++,st=fwePlay(ctx,t.inst,{triv:true,dest:N.in,in:N.in,end:0},p,ctx.currentTime+.002,3600,v||.85,tag);if(!st)return null;pvFlush(st);return{off(fast){pvSend(st,{off:[tag,fast?1:0]})}}}return _v.apply(this,arguments)}}
if(typeof OfflineAudioContext!=='undefined'&&!OfflineAudioContext.prototype._fwe){const sr0=OfflineAudioContext.prototype.startRendering;OfflineAudioContext.prototype.startRendering=function(){const m=FWES.get(this);if(m)for(const st of m.values())st.fin&&st.fin();return sr0.apply(this,arguments)};OfflineAudioContext.prototype._fwe=1}
try{CHSENG.push(['al-fila',()=>FWES,I=>fweOK(I)])}catch(e){}
/* a knob or choice that moves while a note rings reaches the engine at once (as 421Thalamus's) */
try{const _c=changed;changed=function(){const r=_c.apply(this,arguments);try{const t=typeof curT==='function'?curT():null;if(t&&fweOK(t.inst))fwePush(t.inst)}catch(e){}return r}}catch(e){}
/* the effect half: the worklet instead of the pass-through, and its report to the picture */
try{if(FXDEF.fila&&NDN.fila){NDN.fila=c=>fweOn()&&!phyNative()?wk(c,'al-fila-fx'):NDN.fila0(c);NDN.fila0=c=>{const g=c.createGain();return{in:g,out:g,set(){}}};
  const _d=VIZX.fila;VIZX.fila=function(g,w,h,f,X){try{if(X&&X.m&&X.m.fr&&X._fwr!==X.m.fr){X._fwr=X.m.fr;if(!phyFeed(String(f.id),X.m.fr,38,'fila'))PHY.st.delete(String(f.id))}}catch(e){}return _d.apply(this,arguments)}}}catch(e){console.warn('task FWE effect',e)}
/* words: Filament plays here now */
try{PHYFR.hint='Model sets the string or tube, Sustain how long it rings';if(PRESETS.fila)PRESETS.fila.desc=PHYFR.desc+'. Plays in the web engine and in 421Thalamus.';
  Object.defineProperty(FXDESC,'fila',{get:()=>PHYFR.desc+'. Plays in the web engine and in 421Thalamus.',enumerable:true,configurable:true})}catch(e){}
