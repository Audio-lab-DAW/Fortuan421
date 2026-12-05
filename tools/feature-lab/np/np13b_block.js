/* v0.000 (task NP 13b, lane V): the Mouth Kit listens in 421Brain. With 421Brain on and an engine that answers 'caps' with vxk
   (alengine 0.61), Listen opens no microphone and no worklet in the page: the Mouth Kit's track goes in the engine's input
   monitoring list (mode In, Settings' input channels), and the native kit (native/instruments/vx_kit.cpp) finds each hit, measures
   it (the al-vxk detector and vxkFeatF, ported), picks the pad from the examples the page sends ('vxk': vxkPool for the current
   window, the gate, teaching, the velocity range, and play false when the hits go to another track) and plays it on the frame
   of the decision. Each hit comes back as {"ev":"vxk"} and goes through vxkFrame as before (pads light, confidence, recording
   into takes, teaching with the engine's 12/20/30 ms features, the open-hat ring-out); the page does not play a pad the engine
   already played. The scene's Mouth Kit carries npvk (its track id). An older engine, 421Brain off or a track id the engine
   cannot carry: the page's own microphone, as before. The web engine is unchanged. */
const NPVK={caps:null,busy:null,eng:null,off:null,sig:{},cur:null,mute:false,pl:new Map(),ver:0};
function npVkId(t){const s=t&&t.id!=null?String(t.id):'';return s&&s.length<48&&!/["\\\u0000-\u001f]/.test(s)?s:''}
function npVkApi(){if(!(typeof NBE!=='undefined'&&NBE.on&&NBE.ready))return null;let A=null;try{A=nbApi()}catch(e){}return A&&A.cmd?A:null}
function npVkHook(A){if(NPVK.eng!==A){try{if(NPVK.off)NPVK.off()}catch(e){}NPVK.eng=A;NPVK.caps=null;NPVK.busy=null;NPVK.sig={};NPVK.off=null}
  if(!NPVK.off&&A.on)NPVK.off=A.on(e=>{if(!e)return;if(e.ev==='vxk'){try{npVkIn(e)}catch(er){console.warn('Mouth Kit in 421Thalamus',er)}}
    else if(e.ev==='restarted'||e.ev==='rate'){NPVK.sig={};NPVK.caps=null}})}
/* true when the engine runs the Mouth Kit's detector (asks 'caps' once per engine) */
async function npVkReady(t){const A=npVkApi();if(!A||!npVkId(t)||!vxnOn(t))return false;npVkHook(A);
  if(NPVK.caps===null){if(!NPVK.busy)NPVK.busy=Promise.resolve().then(()=>A.cmd('caps')).then(r=>{NPVK.caps=!!(r&&r.ok&&r.vxk)}).catch(()=>{NPVK.caps=false}).finally(()=>{NPVK.busy=null});
    try{await NPVK.busy}catch(e){}}
  return NPVK.caps===true}
function npVkHeard(t){const L=VXKT.live;return!!(L&&L.np&&L.t===t&&NPVK.caps===true&&npVkApi())}
/* the velocity range of vxkVel */
function npVkLoHi(){const U=vxkUser();let lo=-42,hi=-12;const a=[];for(const c in U.ex)for(const e of U.ex[c])a.push(e.pk);if(a.length>=6){lo=Math.min(...a)-3;hi=Math.max(...a)+1;if(hi-lo<12)lo=hi-12}return[lo,hi]}
function npVkSr(){const r=typeof NBE!=='undefined'&&NBE.st&&+NBE.st.rate;return r>8000?r:(ctx&&ctx.sampleRate)||48000}
/* the settings the engine's kit needs; sent when they change (a cheap key first, the examples only then) */
function npVkSend(t,force){const A=npVkApi(),id=npVkId(t);if(!A||!id||!t||!vxkOK(t.inst))return;const I=t.inst,U=vxkUser(),D=vxkD(I),sr=npVkSr(),teach=VXKT.teach&&VXKT.teach.t===t?1:0,play=vxkTgtT(I)?0:1;
  const key=[D,I.thr??-48,teach,play,sr,NPVK.ver,VXK_C.map(c=>(U.ex[c]||[]).length).join('.')].join('|');if(!force&&NPVK.sig[id]===key)return;NPVK.sig[id]=key;
  const[lo,hi]=npVkLoHi(),ex=vxkPool(D,sr).map(([c,f])=>[VXK_C.indexOf(c),...Array.from(f,x=>+(+x).toFixed(5))]).filter(r=>r[0]>=0&&r.length===22);
  Promise.resolve().then(()=>A.cmd('vxk',{track:id,cfg:JSON.stringify({thr:I.thr??-48,D,teach,play,lo,hi,ex})})).then(r=>{if(!r||!r.ok)NPVK.sig[id]=''}).catch(()=>{NPVK.sig[id]=''})}
function npVkListen(t){if(VXKT.live)vxkStop();try{ensureCtx()}catch(e){}
  const L=VXKT.live={t,ms:null,node:{port:{postMessage(){}},disconnect(){}},nodes:[],hits:[],lv:-120,n:0,np:1};NPVK.pl.clear();
  npVkSend(t,true);setTimeout(()=>{try{nbMonSync(false)}catch(e){}},0);
  if(!UI.vxsHp){UI.vxsHp=1;try{saveUI()}catch(e){}toast('Mouth Kit: use headphones, so the speakers do not feed back into the microphone.')}
  try{if(curT()===t)renderFx()}catch(e){}return true}
/* a line from the engine's kit: the level, a hit (taught or played) or a ring-out, through the page's own handlers */
function npVkIn(e){const L=VXKT.live;if(!L||!L.np||npVkId(L.t)!==String(e.n))return;const now=ctx?ctx.currentTime:0;
  if(e.m!=null){vxkFrame(L,{m:+e.m});npVkSend(L.t);return}
  if(e.h!=null){const t=Math.max(0,now-(+e.ago||0)/1000);
    if(e.fs){vxkFrame(L,{h:+e.h,t,pk:+e.pk,fs:e.fs});NPVK.ver++;npVkSend(L.t);return}
    if(!e.cls||VXK_C.indexOf(e.cls)<0)return;NPVK.pl.set(+e.h,!!e.played);if(NPVK.pl.size>64)NPVK.pl.delete(NPVK.pl.keys().next().value);
    NPVK.cur={cls:e.cls,conf:Math.max(0,Math.min(1,+e.conf||0))};NPVK.mute=!!e.played;
    try{vxkFrame(L,{h:+e.h,t,pk:+e.pk,D:+e.D||vxkD(L.t.inst),f:[]})}finally{NPVK.cur=null;NPVK.mute=false}return}
  if(e.tl!=null){NPVK.mute=!!NPVK.pl.get(+e.tl);try{vxkFrame(L,{tl:+e.tl,r:+e.r})}finally{NPVK.mute=false}}}
{const _c=vxkClass;vxkClass=function(){if(NPVK.cur)return{cls:NPVK.cur.cls,conf:NPVK.cur.conf};return _c.apply(this,arguments)}}
{const _p=vxkPad;vxkPad=function(){if(NPVK.mute)return;return _p.apply(this,arguments)}}
{const _l=vxkListen;vxkListen=async function(t){try{if(t&&vxkOK(t.inst)&&!(VXKT.live&&VXKT.live.t===t)&&await npVkReady(t))return npVkListen(t)}catch(e){console.warn('Mouth Kit in 421Thalamus',e)}
  return _l.apply(this,arguments)}}
{const _s=vxkStop;vxkStop=function(){const L=VXKT.live;const r=_s.apply(this,arguments);try{if(L&&L.np)setTimeout(()=>{try{nbMonSync(false)}catch(e){}},0)}catch(e){}return r}}
{const _v=vxkSend;vxkSend=function(I){const r=_v.apply(this,arguments);try{const L=VXKT.live;if(L&&L.np&&L.t.inst===I)npVkSend(L.t)}catch(e){}return r}}
{const _m=nbMonMode;nbMonMode=function(t){const r=_m.apply(this,arguments);try{if(r==='off'&&npVkHeard(t))return'in'}catch(e){}return r}}
try{const _ni=niSmpInst;niSmpInst=function(I){const r=_ni.apply(this,arguments);try{if(r&&I&&r.preset==='vxkit'&&typeof NBE!=='undefined'&&NBE.on){const t=S.tracks.find(x=>x.inst===I),id=npVkId(t);if(id)return Object.assign({},r,{npvk:id})}}catch(e){}return r}}catch(e){console.warn('Mouth Kit in 421Thalamus',e)}
/* Forget, a pad choice, a new target track: the next level line sends the new examples */
fxin.addEventListener('click',e=>{try{if(e.target.closest&&e.target.closest('[data-vkb]')&&VXKT.live&&VXKT.live.np){NPVK.ver++;setTimeout(()=>{try{if(VXKT.live&&VXKT.live.np)npVkSend(VXKT.live.t)}catch(er){}},0)}}catch(er){}});
fxin.addEventListener('change',e=>{try{if(e.target.closest&&e.target.closest('select[data-vxkt]')&&VXKT.live&&VXKT.live.np)setTimeout(()=>{try{if(VXKT.live&&VXKT.live.np)npVkSend(VXKT.live.t,true)}catch(er){}},0)}catch(er){}});
/* end of task NP 13b */
