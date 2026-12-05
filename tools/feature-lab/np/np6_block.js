/* v0.000 (task NP 6, lane V): Bounce (a MIDI clip, with its tap point: before effects, after effects, after one device, after
   the fader), Freeze (all, without effects, up to a device), Bounce to new audio track and a MIDI clip dropped on an audio track
   are rendered by 421Brain while it is on. Before, they all rendered in the web engine (OfflineAudioContext). The scene is
   built from the project as nbScene builds it, with the one track only (S.tracks swapped for that one synchronous call, then
   put back): a clip bounce gets a copy of the track holding that clip at beat 0, its devices cut at the tap point (MIDI
   devices kept, as the web chain keeps the note effects), its fader only for 'after the fader'; a freeze gets the track as
   trackRender has already set it (devices cut, fader at 0 dB). Cut again to that track's nodes (npStemCut: its rack nodes
   stay, sends and groups left out), straight to a master at 1 with no master devices, no automation (as the web bounce).
   The engine's render starts on the beat, so the freeze's own latency cut gets that many frames of silence first (it then
   cuts exactly those). A tempo map in a freeze, the engine busy or an error: the web engine renders as before (named once).
   The web engine is unchanged. Names npBx..., NPBX. */
const NPBX={n:0,last:null,fz:null};
function npBxOn(){try{return !!(NBE.on&&NBE.ready&&!NBX.busy&&nbApi()&&nbApi().bounce)}catch(e){return false}}
function npBxScene(x){const keep={tr:S.tracks,mfx:S.mfx,master:S.master,bp:UI.bitPerfect};let r;
  try{S.tracks=[x];S.mfx=[];S.master=0;UI.bitPerfect=true;r=nbScene()}finally{S.tracks=keep.tr;S.mfx=keep.mfx;S.master=keep.master;UI.bitPerfect=keep.bp}
  const c=npStemCut(r.scene,x.id);c.master=1;c.masterFx=[];delete c.nudgeLeadUs;return{scene:c,bufs:npStemBufs(c.nodes,r.bufs)}}
function npBxTrack(t,c,tap){tap=tap||'fx';const stop=String(tap).slice(0,2)==='d:'?String(tap).slice(2):null,fx=[];
  for(const f of t.fx||[]){if(tap!=='in'||MIDIFX.has(f.type))fx.push(f);if(stop&&f.id===stop)break}
  const fd=tap==='fader';return Object.assign({},t,{clips:[Object.assign({},c,{start:0,mute:false})],fx,vol:fd?(+t.vol||0)*ftF27G(t):1,pan:fd?(+t.pan||0):0,mute:false,solo:false})}
async function npBxRender(x,b0,b1,tail,sr,prog){const A=nbApi();await NBE.q;const sc=npBxScene(x);
  const vst=sc.scene.nodes.some(n=>(n.inst&&n.inst.preset==='vst3')||(n.fx||[]).some(f=>f.type==='vst3')),rate=vst&&ctx?ctx.sampleRate:sr;
  const off=A.on(e=>{if(e&&e.ev==='bounce'&&prog)try{prog(Math.min(.99,+e.done||0))}catch(q){}});
  NBX.busy=true;let r;try{r=await A.bounce(sc.scene,sc.bufs,{from:b0,to:b1,tail:tail||0,rate,auto:'[]'})}finally{off();NBX.busy=false;NBE.last={on:false,pass:-1}}
  if(!r||!r.ok)throw new Error('421Thalamus could not render it ('+((r&&r.error)||'no answer')+')');
  for(const b of sc.bufs)NBE.sentKeys.add(b.key);
  let buf=new AudioBuffer({numberOfChannels:2,length:Math.max(1,r.L.length),sampleRate:r.rate});buf.copyToChannel(r.L,0);buf.copyToChannel(r.R,1);
  if(r.rate!==sr){const oc=new OfflineAudioContext(2,Math.max(1,Math.round(r.L.length*sr/r.rate)),sr),s=oc.createBufferSource();s.buffer=buf;s.connect(oc.destination);s.start(0);buf=await oc.startRendering()}
  NPBX.n++;NPBX.last={id:String(x.id),nodes:sc.scene.nodes.length,fx:(sc.scene.nodes[0]&&sc.scene.nodes[0].fx||[]).length,rate:r.rate,frames:r.L.length};return buf}
function npBxFit(buf,pre,len){const n=Math.max(1,len==null?buf.length+pre:len),o=new AudioBuffer({numberOfChannels:2,length:n,sampleRate:buf.sampleRate});
  for(let k=0;k<2;k++){const d=buf.getChannelData(Math.min(k,buf.numberOfChannels-1)),m=Math.max(0,Math.min(d.length,n-pre));if(m>0)o.copyToChannel(d.subarray(0,m),k,pre)}return o}
const npBxWarn=e=>{console.warn('Fortuan 4:2:1 native bounce',e);toast(((e&&e.message)||'421Thalamus could not render it')+'; the web engine renders it instead.')};
try{const _br=bounceRender;bounceRender=async function(t,c,prog,rq,seed,tail0,tap){
  if(!npBxOn()||!t||!t.inst||!c||!c.notes)return _br.apply(this,arguments);
  const sr=44100,tail=tail0>0?tail0:3;
  try{const b=await npBxRender(npBxTrack(t,c,tap),0,c.len,tail,sr,prog);return npBxFit(b,0,Math.ceil((c.len*60/S.bpm+tail)*sr))}catch(e){npBxWarn(e)}
  return _br.apply(this,arguments)}}catch(e){}
try{const _tr=trackRender;trackRender=async function(t){const was=NPBX.fz;NPBX.fz=t;try{return await _tr.apply(this,arguments)}finally{NPBX.fz=was}}}catch(e){}
try{const _rmc=renderMixChunked;renderMixChunked=async function(sr,b0,b1,tail,lim,only,prog,fastMode){const t=NPBX.fz;
  if(!t||only==null||String(only)!==String(t.id)||!npBxOn()||tmapOn())return _rmc.apply(this,arguments);
  try{const b=await npBxRender(Object.assign({},t,{mute:false,solo:false}),b0,b1,tail,sr,prog);const pre=UI.pdc===false?0:trkLat(t,sr);return npBxFit(b,pre>0?pre:0)}catch(e){npBxWarn(e)}
  return _rmc.apply(this,arguments)}}catch(e){}
/* end of task NP 6 */
