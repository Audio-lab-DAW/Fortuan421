/* v0.000 (task NP 25, lane V): the Voice device's Live in 421Thalamus (alengine 0.89). Before: Live opened the microphone into
   the web engine's Voice only, so with 421Thalamus on the voice went silent as soon as Play muted the web engine (and while
   stopped it played from the web engine beside 421Thalamus). Now, with an engine that answers 'caps' with voiceIn, a track whose
   Voice is Live goes in the engine's input monitoring list in the new mode "add" (the Voice's input channel, 1, 2 or both
   averaged, times its mic gain): 421Thalamus adds the input (Settings' audio input) to the track's own sound right before its
   chain, so its native Voice (dev_voice.h) sings it, playing or stopped, at the engine's buffer. The list then goes through the
   new command 'vxin' (= 'monitor' plus "add"); without a Live Voice, NB's nbMonSync sends 'monitor' as before. The page keeps
   its microphone and worklet for the pitch read-out and for Record (takes), with the Voice node's own output at 0 while the
   engine hears that track, so nothing plays twice. An older engine, 421Thalamus off or the master's Voice: as before.
   The web engine is unchanged. */
const NPVO={caps:null,busy:false,at:0,eng:null,ids:new Set(),told:false,mu:new Set()};
function npVoCaps(){if(!(typeof NBE!=='undefined'&&NBE.on&&NBE.ready)){NPVO.caps=null;NPVO.eng=null;return false}
  let A=null;try{A=nbApi()}catch(e){}if(!A||!A.cmd)return false;if(NPVO.eng!==A){NPVO.eng=A;NPVO.caps=null}
  if(NPVO.caps===null&&!NPVO.busy&&performance.now()-NPVO.at>3000){NPVO.busy=true;NPVO.at=performance.now();
    Promise.resolve().then(()=>A.cmd('caps')).then(r=>{NPVO.caps=!!(r&&r.ok&&r.voiceIn)}).catch(()=>{NPVO.caps=false}).finally(()=>{NPVO.busy=false})}
  return NPVO.caps===true}
function npVoFx(t){try{if(!t||(typeof MSTO!=='undefined'&&t===MSTO)||!S.tracks.includes(t))return null;for(const f of t.fx||[])if(f&&f.type==='voice'&&f.on!==false&&vxIsLive(f))return f}catch(e){}return null}
function npVoWant(t){try{return!!(npVoFx(t)&&npVoCaps())}catch(e){return false}}
function npVoCh(f){const c=f&&f.p&&f.p.inCh||'1';return c==='2'?[1]:c==='b'?[0,1]:[0]}
function npVoGain(f){const g=f&&f.p&&f.p.mg!=null?+f.p.mg:1;return isFinite(g)?Math.max(0,Math.min(4,g)):1}
{const _m=nbMonMode;nbMonMode=function(t){const r=_m.apply(this,arguments);try{if(r==='off'&&npVoWant(t))return'add'}catch(e){}return r}}
/* the list through 'vxin' (NB's nbMonSync, line for line, plus the Voice's channel and gain) */
async function npVoSync(force,L){const A=nbApi();if(!A||!A.cmd||NBMO.busy)return;
  const ch=UI.inCh==='r'?[1]:UI.inCh==='l'?[0]:[0,1];
  const T=L.map(([t,m])=>{const o={id:String(t.id).slice(0,47),ch,mode:m,armed:!!t.arm};if(m==='add'){const f=npVoFx(t);o.ch=npVoCh(f);o.gain=npVoGain(f)}return o});
  const sig='vxin|'+JSON.stringify(T)+'|'+(UI.inDev||'');if(!force&&sig===NBMO.sig)return;
  NBMO.busy=true;NBMO.sig=sig;const was=NBMO.ids.size;
  try{let uid='';const name=await nbInName();
    if(name){const d=await A.cmd('devices');const w=String(name).trim().toLowerCase();const hit=w&&(d&&d.devices||[]).find(x=>x.inChannels>0&&x.name&&(w.includes(x.name.toLowerCase())||x.name.toLowerCase().includes(w)));if(hit&&hit.uid)uid=hit.uid}
    const o={tracks:JSON.stringify(T)};if(uid)o.uid=uid;
    const r=await A.cmd('vxin',o);const ok=!!(r&&r.ok);
    NBMO.ids=new Set(ok?T.map(x=>x.id):[]);NBMO.ms=ok?+r.latencyMs||0:0;NPVO.ids=new Set(ok?T.filter(x=>x.mode==='add').map(x=>x.id):[]);
    if(!ok){const e=(r&&r.error)||'no answer';if(e!==NBMO.err)toast('421Thalamus could not play the input ('+e+').');NBMO.err=e}else{NBMO.err='';
      if(!NPVO.told&&NPVO.ids.size){NPVO.told=true;toast('Live plays through 421Thalamus, from the audio input chosen in Settings.')}}}
  catch(e){NBMO.ids=new Set();NPVO.ids=new Set()}finally{NBMO.busy=false}
  if(was||NBMO.ids.size){try{if(typeof inWireAll==='function')inWireAll()}catch(e){}}
  npVoOut()}
{const _s=nbMonSync;nbMonSync=async function(force){try{const A=nbApi();
    if(A&&A.cmd&&!NBMO.busy&&NBE.on&&NBE.ready){const L=S.tracks.map(t=>[t,nbMonMode(t)]).filter(x=>x[1]!=='off');if(L.some(x=>x[1]==='add'))return await npVoSync(force,L)}}catch(e){}
  if(NPVO.ids.size&&!NBMO.busy){NPVO.ids=new Set();if(String(NBMO.sig).startsWith('vxin|'))NBMO.sig='-'}
  const r=await _s.apply(this,arguments);npVoOut();return r}}
/* the web Voice's own output is 0 while 421Thalamus hears that track (its worklet still reads the pitch and records takes) */
function npVoOut(){try{const on=!!(typeof NBE!=='undefined'&&NBE.on&&NBE.ready),now=new Set();
  if(on&&NPVO.ids.size)for(const t of S.tracks){if(!NPVO.ids.has(String(t.id)))continue;const f=npVoFx(t);const X=f&&vxXOf(f);if(X&&X.out)now.add(X)}
  for(const X of now)if(!NPVO.mu.has(X)){try{X.out.gain.setTargetAtTime(0,X.out.context.currentTime,.005)}catch(e){}NPVO.mu.add(X)}
  for(const X of[...NPVO.mu])if(!now.has(X)){try{X.out.gain.setTargetAtTime(1,X.out.context.currentTime,.005)}catch(e){}NPVO.mu.delete(X)}}catch(e){}}
NPVO.tm=setInterval(npVoOut,250);
/* end of task NP 25 */
