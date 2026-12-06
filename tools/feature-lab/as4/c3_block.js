/* the cockpit's view of the settings: the song keeps choices as the plain panel does; the cockpit gets what it reads (AS2's doc 1) */
const AS4CK={ck:null,host:null,tid:null,io:null,ro:null,vis:false,want:0,more:false,last:-1e9,draws:0,ms:0,max:0,fed:0,lines:0,ix:new Set(),ixAt:-1e9,
  rep:new Map(),V:null,ug:0,mounts:0,calm:false};
function as4cView(){return(UI.as4View||'cockpit')==='plain'?'plain':'cockpit'}
function as4cIso(){try{return as4Tabs()}catch(e){return[['basic','Basic shapes']]}}
function as4cIn(I){const V={};for(const k in AS4.p)V[k]=+(I[k]??AS4.p[k][2]);for(const k in AS4.sw)V[k]=+I[k]?1:0;for(const k in AS4.init)V[k]=I[k]??AS4.init[k];
  for(const k of AS4.AIM)V[k]=as4Aims(I,k);V.mode=I.mode||'Pulse';V.asel=+I.asel||1;V.suboct=+I.suboct||0;V.lsync=I.lsync==='Note'?'Sync':'Free';
  for(const k of['w1sync','w2sync'])V[k]=I[k]==='Note'?1:0;const T=as4cIso(),i=T.findIndex(x=>x[0]===I.iso);V.iso=I.iso==='sample'?T.length:Math.max(0,i);
  V.text=String(I.text||'');V.sname=String(I.sname||'');V.abd=+I.abd?1:0;return V}
/* one control moved in the cockpit: written into the song in the plain panel's form, sent on (changed), the title line shows it */
function as4cSet(t,id,v){const I=t&&t.inst;if(!as4OK(I))return;const V=AS4CK.V;if(V)V[id]=v;
  if(id==='abd'){as4Abduct(t,!!v);return}
  if(AS4.AIM.includes(id)){I[id]=(Array.isArray(v)?v:[]).filter(x=>AS4.p[x]).slice(0,3).join(',')}
  else if(id==='text')I.text=String(v||'').slice(0,AS4.TEXTMAX);
  else if(id==='lsync')I.lsync=v==='Sync'||v===1?'Note':'Free';
  else if(id==='w1sync'||id==='w2sync')I[id]=+v?'Note':'Free';
  else if(id==='iso'){const T=as4cIso(),n=+v|0;if(n>=T.length||v==='sample'){if(I.buf&&typeof BUFS!=='undefined'&&BUFS.has(I.buf))I.iso='sample';else{as4Load(t);return}}else I.iso=T[Math.max(0,n)][0]}
  else if(id==='mode')I.mode=typeof v==='number'?AS4.modes[v]||'Pulse':String(v);
  else if(id==='asel')I.asel=clamp(+v|0,1,3);else if(id==='suboct')I.suboct=clamp(+v|0,-2,0);
  else if(AS4.p[id]){const d=AS4.p[id];I[id]=clamp(+v,d[0],d[1])}
  else if(id in AS4.sw)I[id]=+v?1:0;
  else if(id in AS4.init)I[id]=String(v);
  else return;changed(false)}
/* the report: 421Thalamus's meter line carries "di":{"<track id>":[n, v...]} (alengine 0.79). Proxima Centauri's numbers (proposed
   to AS3 in the log, 61 at most): 0 voices, 1 focus error 0..1, 2 abduction 0..1, 3 F1 Hz, 4 F2 Hz, 5..7 the three amplifiers' levels
   0..1, 8 emissions per cycle, 9 which fired (bits), 10 the voice's level 0..1 (-1 not sent), 11 syllables spoken (-1), 12 the Beam's
   sweep 1..0 (-1), 13.. one cycle of the wave (up to 48 points, -1..1), stretched to the cockpit's 256. */
function as4cRep(id){let r=AS4CK.rep.get(id);if(!r){r={wave:new Float32Array(256),flags:new Uint8Array(8),amp:new Float32Array(3),nf:1,ferr:0,abd:0,f1:500,f2:1500,voices:0,env:undefined,syl:undefined,benv:undefined,at:-1e9};AS4CK.rep.set(id,r)}return r}
function as4cIs(id){if(AS4CK.ix.has(id))return true;const now=performance.now();if(now-AS4CK.ixAt<500)return false;AS4CK.ixAt=now;AS4CK.ix.clear();
  try{for(const t of S.tracks)if(as4OK(t.inst))AS4CK.ix.add(String(t.id))}catch(e){}return AS4CK.ix.has(id)}
function as4cFeed(id,a){if(!a||typeof a.length!=='number'||a.length<14)return false;const r=as4cRep(String(id)),N=x=>{x=+x;return Number.isFinite(x)?x:0};
  r.voices=Math.max(0,N(a[1]));r.ferr=clamp(N(a[2]),0,1);r.abd=clamp(N(a[3]),0,1);r.f1=N(a[4])||500;r.f2=N(a[5])||1500;for(let i=0;i<3;i++)r.amp[i]=clamp(N(a[6+i]),0,1);
  r.nf=clamp(Math.round(N(a[9]))||1,1,8);const fb=N(a[10])|0;for(let i=0;i<8;i++)r.flags[i]=fb>>i&1;
  const opt=(i)=>{const x=N(a[i]);return x<0?undefined:x};r.env=opt(11);r.syl=opt(12);r.benv=opt(13);
  const m=a.length-14,W=r.wave;if(m>=2){for(let i=0;i<256;i++){const p=i*(m-1)/255,k=Math.min(m-2,p|0),f=p-k;W[i]=clamp(N(a[14+k])*(1-f)+N(a[15+k])*f,-1,1)}}else W.fill(0);
  r.at=AS4CK.last=performance.now();AS4CK.fed++;if(AS4CK.ck&&AS4CK.tid===String(id))AS4CK.want=1;return true}
function as4cInDi(di){AS4CK.lines++;for(const id in di)if(as4cIs(id))as4cFeed(id,di[id])}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.di)as4cInDi(e.di)}catch(err){}return r}}
/* frames: only while the cockpit is mounted and on screen and something moves (a report came in, a drag, a note still sounding) */
function as4cBusy(now){return!!(AS4CK.ck&&AS4CK.vis&&(AS4CK.want||AS4CK.more||now-AS4CK.last<400))}
setTimeout(()=>{try{if(typeof PX_HOOKS==='object'&&PX_HOOKS&&PX_HOOKS.busy&&!PX_HOOKS.busy.includes(as4cBusy))PX_HOOKS.busy.push(as4cBusy)}catch(e){console.error('task AS4 C3',e)}},0);
function as4cKick(){AS4CK.want=1;try{if(typeof PX_HOOKS==='object'&&PX_HOOKS&&PX_HOOKS.wake)PX_HOOKS.wake()}catch(e){}}
function as4cTick(){const c=AS4CK.ck;if(!c||!AS4CK.vis)return;const now=performance.now();if(!(AS4CK.want||AS4CK.more||now-AS4CK.last<400))return;AS4CK.want=0;
  const r=AS4CK.rep.get(AS4CK.tid);if(r&&r.voices>0&&now-r.at>600){r.voices=0;r.amp.fill(0);r.env=r.env===undefined?undefined:0;r.abd=0}/* the reports stopped: let it rest */
  const t0=performance.now();try{AS4CK.more=!!c.draw(now/1000)}catch(e){AS4CK.more=false;if(!AS4CK.err){AS4CK.err=1;console.warn(ACEN_NAME+' cockpit',e)}}
  const ms=performance.now()-t0;AS4CK.draws++;AS4CK.ms+=ms;if(ms>AS4CK.max)AS4CK.max=ms}
{const _d=drawIV;drawIV=function(){const r=_d.apply(this,arguments);if(!IBCTX)as4cTick();return r}}
/* the panel: a strip with the Cockpit / Plain switch, the value being moved and the engine note, then the cockpit's container */
function as4cBar(cock){const v=as4cView();return`<div class="as4cv" role="group" aria-label="${esc(ACEN_NAME)} view"><div class="as4seg">${[['cockpit','Cockpit','The cockpit: the reactor, beams and hologram move with the sound.'],['plain','Plain','The plain panel: every control as a knob or a picker, for small screens and screen readers.']].map(([k,l,tp])=>
  `<button class="smtg${v===k?' on':''}" data-as4v="${k}" aria-pressed="${v===k}" title="${esc(tp)}">${l}</button>`).join('')}</div>${cock?`<button class="smtg" data-as4v="pop" title="${UI.devPop?'Put the devices back in the dock.':'Open the devices in their own window, where the cockpit is shown at full size.'}">${UI.devPop?'Back to the dock':'Larger'}</button>`:''}${cock?`<span class="as4ro" aria-hidden="true"></span>`:''}${as4Native()?'':`<span class="as4cn">${esc(as4Eng())}</span>`}</div>`}
{const _p=as4Panel;as4Panel=function(t,I){if(as4cView()==='plain')return _p(t,I).replace('<div class="as4d0">','<div class="as4d0">'+as4cBar(false));
  return instShell(t,I,esc(ACEN_NAME),`<div class="as4cw">${as4cBar(true)}<div class="as4ck" data-as4ck="${esc(String(t.id))}" aria-label="${esc(ACEN_NAME)} cockpit"></div></div>`,'as4d as4cd')}}
/* mounted after the panel is built; a rebuilt panel (undo, a preset, another track) gets a fresh cockpit with the song's values */
function as4cUnmount(){const c=AS4CK.ck;AS4CK.ck=null;AS4CK.host=null;AS4CK.vis=false;AS4CK.more=false;try{if(AS4CK.io)AS4CK.io.disconnect();if(AS4CK.ro)AS4CK.ro.disconnect()}catch(e){}if(c)try{c.destroy()}catch(e){}}
function as4cMount(){let h=null;try{h=fxin.querySelector('.as4ck')}catch(e){}if(h&&h===AS4CK.host)return;as4cUnmount();if(!h)return;
  const t=S.tracks.find(x=>String(x.id)===h.dataset.as4ck);if(!t||!as4OK(t.inst))return;AS4CK.V=as4cIn(t.inst);AS4CK.tid=String(t.id);const R=as4cRep(AS4CK.tid);
  let calm=false;try{calm=matchMedia('(prefers-reduced-motion: reduce)').matches}catch(e){}AS4CK.calm=calm;
  const ro=h.parentNode.querySelector('.as4ro');
  try{AS4CK.ck=asCockpit(h,AS4CK.V,R,{set:(id,v)=>{const tt=S.tracks.find(x=>String(x.id)===AS4CK.tid);if(tt)as4cSet(tt,id,v)},kick:as4cKick,
    readout:x=>{if(ro)ro.textContent=x},sample:f=>{const tt=S.tracks.find(x=>String(x.id)===AS4CK.tid);if(tt&&f)as4File(tt,f)},
    storeB:()=>{const tt=S.tracks.find(x=>String(x.id)===AS4CK.tid);if(tt)as4SetB(tt)},isotopes:as4cIso().map(x=>x[1]),reduced:calm,auto:true})}
  catch(e){console.warn(ACEN_NAME+' cockpit',e);AS4CK.ck=null;return}
  AS4CK.host=h;AS4CK.mounts++;AS4CK.vis=true;AS4CK.want=1;
  try{AS4CK.io=new IntersectionObserver(en=>{for(const x of en)AS4CK.vis=x.isIntersecting;if(AS4CK.vis&&AS4CK.ck){AS4CK.ck.changed();as4cKick()}});AS4CK.io.observe(h)}catch(e){}
  try{let first=true;AS4CK.ro=new ResizeObserver(()=>{if(first){first=false;return}if(AS4CK.ck){AS4CK.ck.resize();as4cKick()}});AS4CK.ro.observe(h)}catch(e){}
  as4cKick()}
{const _r=renderFx;renderFx=function(){const r=_r.apply(this,arguments);try{as4cMount()}catch(e){console.warn('task AS4 C3',e)}return r}}
try{if(typeof PRESETS==='object'&&PRESETS.acen){
  fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-as4v]');if(!b)return;e.stopImmediatePropagation();if(b.dataset.as4v==='pop'){try{devPop(!UI.devPop)}catch(er){}renderFx();return}UI.as4View=b.dataset.as4v;try{saveUI()}catch(er){}renderFx()},true);
  /* one undo step per press or per key held in the cockpit (the text box keeps its own: the plain panel's input handler) */
  fxin.addEventListener('pointerdown',e=>{if(e.button!==0||!e.target.closest||!e.target.closest('.as4ck'))return;if(e.target.closest('textarea,input[type="text"]'))return;try{pushUndo()}catch(er){}},true);
  fxin.addEventListener('keydown',e=>{if(!e.target.closest||!e.target.closest('.as4ck')||e.target.closest('textarea,input[type="text"]'))return;const now=performance.now();if(now-AS4CK.ug>800){AS4CK.ug=now;try{pushUndo()}catch(er){}}},true);
}}catch(e){console.warn('Fortuan 4:2:1 '+ACEN_NAME+' cockpit',e)}
{const st=document.createElement('style');st.textContent=`.as4cd .as4cw{display:flex;flex-direction:column;gap:4px;min-width:0}
.as4d .as4cv{display:flex;align-items:center;gap:10px;font-size:11px;min-height:24px}.as4d .as4cv .as4seg{display:flex;gap:2px}.as4d .as4cv .smtg{height:22px;min-height:22px;font-size:11px;padding:0 10px;margin:0}
.as4d .as4ro{font-variant-numeric:tabular-nums;color:color-mix(in srgb,currentColor 80%,transparent);white-space:pre;min-width:180px}.as4d .as4cn{color:color-mix(in srgb,currentColor 72%,transparent)}
.as4d .as4d0 .as4cv{margin-bottom:6px}
.as4cd .as4cw{height:100%;gap:8px}.as4cd .as4ck{position:relative;flex:1 1 auto;min-height:0;align-self:flex-start;aspect-ratio:560/300;max-width:calc(100vw - 80px);border-radius:12px;overflow:hidden;background:#05060a;color-scheme:dark}
#devWin .as4cd .as4ck{aspect-ratio:900/420}`;document.head.appendChild(st)}
/* for tests and the scheduling chat: feed a stand-in report, tick, read the counters */
window.AS4_HOOKS=Object.assign(window.AS4_HOOKS||{},{feed:as4cFeed,tick:as4cTick,ck:()=>AS4CK.ck,stat:()=>({draws:AS4CK.draws,ms:AS4CK.draws?AS4CK.ms/AS4CK.draws:0,max:AS4CK.max,fed:AS4CK.fed,lines:AS4CK.lines,mounts:AS4CK.mounts,vis:AS4CK.vis,more:AS4CK.more,ck:AS4CK.ck?AS4CK.ck.stats():null}),
  reset:()=>{AS4CK.draws=0;AS4CK.ms=0;AS4CK.max=0}});
