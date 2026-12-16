/* ===== task NB: the native engine bridge (N2c). One block, owned by task NB; nothing else in the page calls into it.
   Off by default: the web engine plays as always. The switch (UI.nbNative; the desktop app's View menu, or nbToggle())
   turns it on: the desktop shell starts the native engine (alengine), the page sends it the project as a mixer scene
   (tracks, instruments and MIDI clips, audio clips, devices, groups, sends, the master) and follows its own transport:
   Play, Stop, a jump (a new Play) and the loop go to the engine, which plays the song on the Mac's output itself. While
   the transport runs the web engine's output is muted (MON.out); live playing from the keys outside playback stays on
   the web engine (pick L14). An edit sends the scene again (about once a second while it differs).
   Timing nudges (lane J's H29) go as nudgeUs per node and nudgeLeadUs (alengine 0.24).
   Not yet: tempo changes (the engine plays at S.bpm), clip fades and envelopes, VST3 parameter lanes, pre-fader sends, devices
   and instruments without a native version (left out; the toast names them). Mac desktop app only. ===== */
const NBE={failed:false,on:false,busy:false,ready:false,sent:'',keys:new WeakMap(),k:0,sentKeys:new Set(),last:{on:false,pass:-1},starts:0,loop:'',timer:null,q:Promise.resolve(),off:null,info:null};
function nbApi(){return window.audiolabDesktop&&window.audiolabDesktop.nativeEngine||null}
function nbKey(buf){let k=NBE.keys.get(buf);if(!k){k='nb'+Date.now().toString(36)+'_'+(++NBE.k);NBE.keys.set(buf,k)}return k}
function nbFx(list){return(list||[]).filter(f=>f&&f.on!==false&&f.type).map(f=>({type:f.type,id:f.id,p:f.type==='vst3'?(f.p||{}):nbFxP(f)}))}   /* task NB costs (alengine 0.54): id names the device in status costs (FT-F37's CPU badges); a VST3 effect: {type:'vst3',p:{path,uid,name,key,state}} as the engine reads it */
/* task NB run 41: the device's High quality switch (sqOf, non-enumerable p._sq on the page) goes to the engine as p._sq */
/* task NB FX run 48: a clip's notes after the track's Arpeggiator, MIDI Toolkit and Bouncy Notes (the web engine's own mfxNotes, so the
   patterns are the same note for note); the Chord is the engine's own (dev_midi.h), for clips and keys alike */
function nbMfx(t,ns){try{return typeof mfxNotes==='function'?mfxNotes(t,ns):ns}catch(e){return ns}}
function nbFxP(f){const p=f.p||{};let q=null;try{q=typeof sqOf==='function'?sqOf(f):(p._sq||null)}catch(e){}return q?Object.assign({},p,{_sq:q}):p}
/* task NB send lanes (alengine 0.45): a send whose lane has points (t:<track>:sd-<return>, lane C's FX throws) is in the scene even at
   level 0, and a send's level is a value like a volume (nbVals, 'params' with k 'send'), not structure: a throw or a playing send lane no
   longer sends the whole song again; the lane itself plays in the engine (nbAutoList, k 'send'). */
function nbSdLane(t,rid){const L=(S.pauto||{})['t:'+t.id+':sd-'+rid];return!!(L&&L.length)}
function nbSdRids(t){const o=new Set(Object.keys(t.sends||{})),A=S.pauto||{},p='t:'+t.id+':sd-';for(const k in A)if(k.startsWith(p)&&A[k]&&A[k].length)o.add(k.slice(p.length));return[...o]}
function nbScene(lite){   /* lite (the knob check every 25 ms): no clips, no sounds */
  const solo=S.tracks.some(t=>t.solo),ids=new Set(S.tracks.map(t=>String(t.id))),nodes=[],inputs={'@master':[]},bufs=[],add=(to,c)=>{(inputs[to]=inputs[to]||[]).push(c)};
  let NG=null;if(!lite&&typeof ltNgPlan==='function'){try{const P=ltNgPlan(1e6,false);if(P&&P.any)NG=P}catch(e){NG=null}}   /* task NB H29: lane J's timing nudge, its plan at 1 MHz = microseconds (alengine 0.24) */
  for(const t of S.tracks){const id=String(t.id),aud=trkAudible(t,solo),bus=t.kind==='group'||t.kind==='return';
    const n={id,kind:bus?t.kind:(t.inst?'midi':'audio'),vol:aud?(+t.vol||0):0,pan:+t.pan||0,fx:nbFx(t.fx)};
    if(NG){const x=NG.x.get(t.id);if(x>0)n.nudgeUs=x}
    if(lite){if(!bus&&t.inst)n.inst=niSmpInst(t.inst,null)}
    else if(!bus&&t.inst)n.inst=niSmpInst(t.inst,bufs),n.clips=(t.clips||[]).filter(c=>c.notes&&!c.mute).map(c=>{const o={s:c.start,l:c.len,off:c.off||0,notes:nbMfx(t,c.notes)};if(c.cc){const C={};for(const k in c.cc)if((k==='pb'||/^\d+$/.test(k))&&c.cc[k]&&c.cc[k].length)C[k]=c.cc[k];if(Object.keys(C).length)o.cc=C}return o});/* alengine 0.19: the clip's pitch bend and controller lanes play in the engine too */
    else if(!bus){n.aclips=[];for(const c of t.clips||[]){if(c.notes||c.mute)continue;const B=srcView(c);if(!B||!B.buf)continue;const key=nbKey(B.buf),[o1,d1]=clipAudioSpan(c,0);
      const A={key,at:c.start,off:o1,dur:d1,gain:Math.pow(10,(c.gain||0)/20)},sp=(b0,b1)=>typeof secSpan==='function'?secSpan(b0,b1):(b1-b0)*60/S.bpm;
      if(c.fi>0){A.fi=sp(c.start,c.start+c.fi);A.ki=fadeK(c.fic)}if(c.fo>0){A.fo=sp(c.start+c.len-c.fo,c.start+c.len);A.ko=fadeK(c.foc)}   /* clip fades (alengine 0.20) */
      n.aclips.push(A);
      if(!NBE.sentKeys.has(key)&&!bufs.some(b=>b.key===key)){const ch=[];for(let i=0;i<Math.min(2,B.buf.numberOfChannels);i++)ch.push(B.buf.getChannelData(i));bufs.push({key,sr:B.buf.sampleRate,ch})}}}
    nodes.push(n);
    const d=mxDestT(t),to=d&&ids.has(String(d.id))&&String(d.id)!==id?String(d.id):'@master';add(to,{from:id});
    if(t.kind!=='return')for(const rid of nbSdRids(t)){const lv=+(t.sends||{})[rid]||0;if((!(lv>0)&&!nbSdLane(t,rid))||!ids.has(String(rid))||String(rid)===id)continue;add(String(rid),{from:id,send:Math.max(0,lv)})}}
  const scene={sr:ctx?ctx.sampleRate:48000,quantum:128,bpm:S.bpm,master:masterGain(),masterFx:nbFx(S.mfx),nodes,inputs};if(NG&&NG.sh>0)scene.nudgeLeadUs=NG.sh;
  return{scene,bufs};
}
/* task NI run 9: Emit and Vector Grain play the user's sample natively too (the same "sfile") */
const NI_SMPI=new Set(['sampler','emit','vgrain']);
/* ---- task NI (native instruments): the Sampler's own sample (a dropped or loaded file, BUFS) goes to the engine like an
   audio clip's: the same key and WAV file (bufs), named in the instrument as "sfile" (the shell maps it to the file; the
   engine's scene_load reads it). The built-in samples ('@choir', '@glass', '@rain') are made by the engine itself. The same
   object in the lite and the full scene, so the structure check sees no change. ---- */
function niSmpInst(I,bufs){if(I&&I.preset==='grid')return niGridInst(I);if(I&&(I.preset==='wtab'||I.preset==='venom'))return niWtuInst(I);if(!I||!NI_SMPI.has(I.preset)||typeof I.buf!=='string'||I.buf[0]==='@'||typeof BUFS==='undefined'||!BUFS.has(I.buf))return I;
  const E=BUFS.get(I.buf),B=E&&E.buf;if(!B||!B.numberOfChannels)return I;const key=nbKey(B);
  if(bufs&&!NBE.sentKeys.has(key)&&!bufs.some(b=>b.key===key)){const ch=[];for(let i=0;i<Math.min(2,B.numberOfChannels);i++)ch.push(B.getChannelData(i));bufs.push({key,sr:B.sampleRate,ch})}
  return Object.assign({},I,{sfile:key})}
/* ---- task NI run 5: your own wavetables (SND-10b, S.wtu) reach the engine: the Wavetable's 'u<k>' as "_wtu", Venom's
   A and B tables 16+k as "_wtua" and "_wtub" (the record itself: k, a, b), in the lite and the full scene alike. ---- */
function niWtuInst(I){if(typeof S!=='object'||!S||!S.wtu||!S.wtu.length)return I;const f=k=>S.wtu.find(r=>r.k===k)||null,o={};
  if(I.preset==='wtab'){const w=String(I.wt||'');if(w[0]==='u'){const R=f(+w.slice(1));if(R)o._wtu=R}}
  else{const a=I.aw|0,b=I.bw|0;if(a>=16){const R=f(a-16);if(R)o._wtua=R}if(b>=16){const R=f(b-16);if(R)o._wtub=R}}
  return Object.keys(o).length?Object.assign({},I,o):I}
/* ---- end task NI ---- */
/* ---- task NI run 11: the Grid's patch reaches the engine as its structure (modules with their texts, cables) and its
   numbers as knobs "g<module index>_<key>": a turned module knob is a value (it glides on the sounding notes, no reload);
   a moved tile is no change at all; a new module or cable is a new structure. ---- */
function niGridInst(I){const G=I&&I.g;if(!G||!Array.isArray(G.mods))return I;const o=Object.assign({},I),mods=[];
  G.mods.forEach((m,i)=>{const p={};for(const k in(m.p||{})){const v=m.p[k];if(typeof v==='number')o['g'+i+'_'+k]=v;else p[k]=v}mods.push({id:m.id,type:m.type,p})});
  o.g={mods,cables:(G.cables||[]).map(c=>({a:c.a,ao:c.ao,b:c.b,bi:c.bi}))};return o}
/* ---- end task NI ---- */
function nbRun(f){NBE.q=NBE.q.then(f).catch(e=>console.warn('421Thalamus',e));return NBE.q}
/* task NB, live knobs (the user, 30 Nov 05:56: knobs and automation lag): a scene is split into its structure (tracks,
   devices and their order, instruments' kind and nested settings, clips) and its values (volumes, pans, effects' knobs,
   instruments' number and on/off knobs, the master). Same structure: only the changed values go, as the engine's
   'params' command, applied at its next callback with no reload (voices and tails go on). Sent at once on changed(), and checked every 25 ms; a
   changed structure still sends the whole project (the once-a-second check). Before: every knob waited for that check
   and reloaded the project. */
const NBP={vals:{},sk:'',skLite:'',seq:0,busy:false};
function nbVals(sc){const P={},J=JSON.stringify,num=o=>{const r={};for(const k in o){const v=o[k];if(typeof v==='number'||typeof v==='boolean')r[k]=v}return r};
  P['@master|gain']=J(sc.master);for(const to in sc.inputs||{})for(const c of sc.inputs[to])if(typeof c.send==='number')P[to+'|send|'+c.from]=J(c.send);(sc.masterFx||[]).forEach((f,i)=>{if(f.type!=='vst3')P['@master|fx|'+i]=J(f.p||{})});
  for(const n of sc.nodes){P[n.id+'|vol']=J(n.vol);P[n.id+'|pan']=J(n.pan);(n.fx||[]).forEach((f,i)=>{if(f.type!=='vst3')P[n.id+'|fx|'+i]=J(f.p||{})});
    if(n.inst&&n.inst.preset!=='vst3')P[n.id+'|inst']=J(num(n.inst))}
  return P}
function nbSkel(sc){const fx=l=>(l||[]).map(f=>f.type==='vst3'?{type:'vst3',p:Object.assign({},f.p,{state:0})}:{type:f.type,src:f.p&&f.p.src});
  const inst=o=>{if(!o)return o;if(o.preset==='vst3')return{preset:'vst3',byp:!!o.byp,vst3:Object.assign({},o.vst3,{state:0})};const r={};for(const k in o){const v=o[k];if(typeof v!=='number'&&typeof v!=='boolean')r[k]=v}return r};
  return JSON.stringify(Object.assign({},sc,{master:0,masterFx:fx(sc.masterFx),nodes:sc.nodes.map(n=>Object.assign({},n,{vol:0,pan:0,fx:fx(n.fx),inst:inst(n.inst)})),inputs:Object.fromEntries(Object.entries(sc.inputs||{}).map(([k,a])=>[k,a.map(c=>typeof c.send==='number'?{from:c.from,send:0}:c)]))}))}
/* the values that changed since the engine last got them, as the engine's list; the instruments' knobs one key at a time */
function nbDiff(P){const L=[];for(const k in P){if(NBP.vals[k]===P[k])continue;const [n,w,i]=k.split('|'),v=JSON.parse(P[k]);
    if(w==='vol'||w==='pan'||w==='gain')L.push({n,k:w,v});
    else if(w==='send')L.push({n,k:'send',from:i,v});
    else if(w==='fx')L.push({n,k:'fx',i:+i,p:v});
    else if(w==='inst'){const o=NBP.vals[k]?JSON.parse(NBP.vals[k]):{},d={};for(const x in v)if(o[x]!==v[x])d[x]=v[x];if(Object.keys(d).length)L.push({n,k:'inst',p:d})}}
  return L}
async function nbParams(P){const A=nbApi();const L=nbDiff(P);if(!L.length)return true;const seq=++NBP.seq;
  const t0=performance.now(),r=await A.cmd('params',{seq,list:JSON.stringify(L)});if(!r||!r.ok||(r.missing&&r.missing.length))return false;
  NBP.vals=P;NBE.lastParam={seq,at:t0,ms:performance.now()-t0,n:L.length};return true}
/* the 25 ms check: values only (no clips are built or compared) */
function nbKnobs(){if(!NBE.on||!NBE.ready||!NBP.skLite)return;if(NBP.busy){NBP.again=true;return}NBP.again=false;let sc;try{sc=nbScene(true).scene}catch(e){return}
  if(nbSkel(sc)!==NBP.skLite)return;const P=nbVals(sc);let any=false;for(const k in P)if(NBP.vals[k]!==P[k]){any=true;break}if(!any)return;
  NBP.busy=true;nbRun(()=>nbParams(P).then(ok=>{if(!ok)NBE.sent=''})).finally(()=>{NBP.busy=false;if(NBP.again)nbKnobs()})}
/* task NB, automation in the engine (alengine 0.10): the project's parameter lanes (S.pauto: volume, pan, the master,
   effects' knobs, instruments' knobs) go to the engine as its 'auto' list, once when they change; the engine reads them at
   every quantum (2.7 ms) from its own play position. Before, the page moved the knob every 33 ms (paApply) and sent it
   as a 'params' command: up to 33 ms late plus the trip, in 33 ms steps. paApply still moves the knobs on screen; what it
   sends lands on an automated value only until the next quantum. Each lane: its points (0..1 as drawn, curves as crvF)
   and the knob's own scale sampled at 65 points (spec.v), so the engine needs no table of scales. Not in the engine
   yet: VST3 parameters, macros, the Drum kit's pads, clip envelopes (the page keeps those as before). */
const NBA={pre:'',sent:'',t:0,busy:false,n:0};
const NBA_INST=new Set(['ac','i','pl','pc','sf','k','pz','wt','grw']);   /* instruments' knobs whose last name part is the instrument's own key */
function nbAutoList(){const L=[],solo=S.tracks.some(t=>t.solo),pa=S.pauto||{},M=65;
  const map=f=>{const r=[];for(let j=0;j<M;j++){let v=+f(j/(M-1));if(!isFinite(v))v=0;r.push(Math.round(v*1e6)/1e6)}return r};
  const pts=P=>{const r=[];for(const q of P)r.push(+q.b||0,clamp(+q.v||0,0,1),+q.c||0);return r};
  for(const id in pa){const P=pa[id];if(!P||!P.length||(typeof aqoOff==='function'&&aqoOff(id)))continue;const sp=id.split(':'),e=PAREG.get(id);let o=null;
    if(id==='m:master')o={n:'@master',k:'gain',map:map(n=>{const m=SPEC_MASTER.v(n);return m<=-60?0:(UI.bitPerfect?1:Math.pow(10,(UI.headroom??-6)/20))*Math.pow(10,m/20)})};
    else{const t=S.tracks.find(x=>String(x.id)===sp[1]);if(!t)continue;const bus=t.kind==='group'||t.kind==='return';
      if(sp[0]==='t'&&sp[2]==='vol'){if(!trkAudible(t,solo))continue;o={n:String(t.id),k:'vol',map:map(SPEC_VOL.v)}}
      else if(sp[0]==='t'&&sp[2]==='pan')o={n:String(t.id),k:'pan',map:map(SPEC_PAN.v)};
      else if(sp[0]==='t'&&sp[2]&&sp[2].startsWith('sd-')){const rid=sp[2].slice(3);if(t.kind==='return'||rid===String(t.id)||!S.tracks.some(x=>String(x.id)===rid))continue;o={n:rid,k:'send',from:String(t.id),map:map(SPEC_SEND.v)}}   /* task NB send lanes */
      else if(sp[0]==='f'){const fl=(t.fx||[]).filter(f=>f&&f.on!==false&&f.type),i=fl.findIndex(f=>String(f.id)===sp[2]),k=sp.slice(3).join(':'),m=fl[i];
        if(i<0||m.type==='vst3'||!FXDEF[m.type]||!FXDEF[m.type].p||!FXDEF[m.type].p[k])continue;o={n:String(t.id),k:'fx',i,key:k,map:map(specD(FXDEF[m.type].p[k]).v)}}
      else if((sp[0]==='i'||(sp[0]==='c'&&sp.length===4&&NBA_INST.has(sp[2])))&&!bus&&t.inst&&t.inst.preset!=='vst3'&&e&&e.spec&&/^\w+$/.test(sp[sp.length-1]))
        o={n:String(t.id),k:'inst',key:sp[sp.length-1],map:map(e.spec.v)}}
    if(o){o.pts=pts(P);L.push(o)}}
  return L}
/* sends the lanes when they (or the structure they point into, or mute and solo) changed; at most every 150 ms */
function nbAutoSync(force){if(!NBE.on||!NBE.ready||NBA.busy)return;const now=performance.now();if(!force&&now-NBA.t<150)return;NBA.t=now;let pre;
  try{const solo=S.tracks.some(t=>t.solo);pre=JSON.stringify(S.pauto||{})+'|'+JSON.stringify(S.pautoOff||{})+'|'+NBP.skLite+'|'+S.tracks.map(t=>trkAudible(t,solo)?1:0).join('')+'|'+UI.headroom+'|'+!!UI.bitPerfect+'|'+PAREG.size}catch(e){return}
  if(!force&&pre===NBA.pre)return;let js;try{js=JSON.stringify(nbAutoList())}catch(e){console.warn('AudioLab native automation',e);return}NBA.pre=pre;
  if(!force&&js===NBA.sent)return;const A=nbApi();if(!A)return;NBA.busy=true;
  nbRun(()=>A.cmd('auto',{list:js}).then(r=>{if(r&&r.ok){NBA.sent=js;NBA.n=r.lanes|0;NBA.miss=r.missing||[]}else NBA.pre=''})).finally(()=>{NBA.busy=false})}
/* a change() (a knob let go, a typed value, an undo) goes at once; the 25 ms check catches values set while dragging */
try{const _chN=changed;changed=function(){const r=_chN.apply(this,arguments);try{if(NBE.on&&NBE.ready){queueMicrotask(nbKnobs);queueMicrotask(()=>nbAutoSync(false))}}catch(e){}return r}}catch(e){}
function nbSend(force){const A=nbApi();if(!A||!NBE.ready||NBX.busy)return Promise.resolve();let sc;try{sc=nbScene()}catch(e){console.warn('AudioLab native scene',e);return Promise.resolve()}
  const sk=nbSkel(sc.scene),P=nbVals(sc.scene);
  if(!force&&NBE.sent&&sk===NBP.sk&&!sc.bufs.length)return nbParams(P).then(ok=>{if(!ok){NBE.sent='';return nbSend(true)}});
  const js=JSON.stringify(sc.scene);if(!force&&js===NBE.sent&&!sc.bufs.length)return Promise.resolve();NBE.sent=js;
  const lite=(()=>{try{return nbSkel(nbScene(true).scene)}catch(e){return''}})();
  return A.project(sc.scene,sc.bufs).then(r=>{if(r&&r.ok){for(const b of sc.bufs)NBE.sentKeys.add(b.key);NBP.sk=sk;NBP.skLite=lite;NBP.vals=P;NBE.loads=(NBE.loads||0)+1;NBA.pre='';queueMicrotask(()=>nbAutoSync(true));const first=!NBE.info;NBE.info=r;
    if(first){const sk=(r.skipped||[]).map(s=>s.replace(/^device /,'').replace(/^instrument /,'').replace(/ \(track [^)]*\)$/,'')),u=[...new Set(sk)];toast('421Thalamus plays this song'+(u.length?' (not yet native, left out: '+u.slice(0,6).join(', ')+(u.length>6?' and '+(u.length-6)+' more':'')+')':'')+'.')}}
    else{NBE.sent='';toast('421Thalamus could not take this song: '+((r&&r.error)||'no answer'))}})}
function nbMute(m){try{if(MON&&MON.out&&ctx)MON.out.gain.setTargetAtTime(m?0:1,ctx.currentTime,.005)}catch(e){}}
function nbTick(){if(!NBE.on||!NBE.ready||!ctx||NBX.busy)return;const A=nbApi();if(!A)return;
  const on=!!play.on,lo=S.loop?loopA().toFixed(6)+':'+loopB().toFixed(6):'';
  if(lo!==NBE.loop){NBE.loop=lo;nbRun(()=>A.cmd('loop',lo?{on:true,a:Math.max(0,loopA()),b:Math.max(loopA()+1/64,loopB())}:{on:false}))}
  if(on&&(!NBE.last.on||NBE.last.pass!==NBE.starts)){const ahead=ctx.currentTime<play.t0,beat=ahead?play.b0:Math.max(0,curDisp()),inMs=ahead?Math.min(2000,(play.t0-ctx.currentTime)*1000):0;/* a new Play: its head start; joined late: from where the playhead is */
    nbMute(true);nbRun(()=>nbSend(false)).then(()=>nbRun(()=>A.cmd('play',{beat:Math.max(0,beat),inMs})))}
  else if(!on&&NBE.last.on){nbRun(()=>A.cmd('stop'));setTimeout(()=>{if(!play.on)nbMute(false)},30)}
  NBE.last={on,pass:NBE.starts}}
/* a new Play is a start() (a jump starts again too); the loop's wraps (play.pass++ in the scheduler and loopSync) are not:
   the engine loops by itself, and a play sent at a wrap cut every loop take into short takes (R2) and re-seeked the song */
try{const _sN=start;start=function(){const r=_sN.apply(this,arguments);NBE.starts++;return r}}catch(e){}
async function nbSet(want){const A=nbApi();if(NBE.busy)return;
  if(want&&!A){toast('421Thalamus is in the Mac desktop app only.');return}
  NBE.busy=true;try{
  if(want&&!NBE.on){NBE.failed=false;ensureCtx();const r=await A.start();if(!r||!r.ok){NBE.failed=true;toast('421Thalamus did not start: '+((r&&r.error)||'no answer'));return}
    const o=await A.cmd('open',Object.assign({rate:ctx.sampleRate},typeof akNbDev==='function'?await akNbDev(A):{}));/* task AK hook: the chosen output, not the system default */if(!o||!o.ok){if(typeof nbN2Nt==='function'&&nbN2Nt())nbN2Out(o);else{toast('421Thalamus could not open the output: '+((o&&o.error)||'no answer'),{settings:'audio'});NBE.failed=true;await A.stop();return}}   /* task NB N2: in the Native Test app 421Brain stays on and plays nowhere (N0: never another device) */
    if(!NBE.off)NBE.off=A.on(e=>{if(!e)return;if(e.ev==='gave-up'){toast('421Thalamus stopped; the web engine plays again.');nbSet(false)}else if(e.ev==='restarted'||e.ev==='rate'){NBE.sent='';NBA.pre=NBA.sent='';NBE.last={on:false,pass:-1}}});
    NBE.on=NBE.ready=true;NBE.sent='';NBE.info=null;NBE.loop='\u0000';NBE.last={on:false,pass:NBE.starts};await nbSend(true);
    NBE.timer=setInterval(nbTick,30);NBE.knobT=setInterval(nbKnobs,25);NBE.idle=setInterval(()=>{if(NBE.on&&NBE.ready){nbRun(()=>nbSend(false));nbAutoSync(false)}},1000);UI.nbNative=true;try{saveUI()}catch(e){}}
  else if(!want&&NBE.on){NBE.on=NBE.ready=false;clearInterval(NBE.timer);clearInterval(NBE.knobT);NBP.sk=NBP.skLite='';NBP.vals={};NBA.pre=NBA.sent='';clearInterval(NBE.idle);try{await A.cmd('stop')}catch(e){}try{await A.stop()}catch(e){}nbMute(false);NBE.sentKeys.clear();UI.nbNative=false;try{saveUI()}catch(e){}if(typeof NBN2==='object'&&NBN2.quiet)NBN2.quiet=false;else toast('The web engine plays again.')}
  }finally{NBE.busy=false}}
function nbToggle(){if(typeof nbN2Nt==='function'&&nbN2Nt()){if(NBE.on){toast('In this app 421Thalamus always plays; the web engine takes over only when 421Thalamus cannot start.');return Promise.resolve()}return NBE.busy?Promise.resolve():nbN2Retry()}return nbSet(!NBE.on)}   /* task NB N2: no switch in the Native Test app */
window.nbToggle=nbToggle;
/* the command palette: "Play through 421Brain, the native engine" (desktop app on the Mac) */
try{if(nbApi()&&typeof SCA!=='undefined'&&typeof SCM!=='undefined'&&!SCM.has('nb.native')){SCA.push({id:'nb.native',g:'help',l:'Play through 421Thalamus, the native engine (on/off)',d:'test: 421Thalamus plays the song, the web engine stays as the way back',ic:'M5 4l10 6-10 6z',run:()=>nbToggle()});SCM.set('nb.native',SCA[SCA.length-1])}}catch(e){}
/* the switch stays where the user left it: on again after the first Play of the next start (the page's sound starts then) */
setInterval(()=>{if(UI.nbNative&&!NBE.on&&!NBE.busy&&!NBE.failed&&ctx&&nbApi())nbSet(true)},1500);
/* --- VST3 plug-ins (task NB, N4 part 2): played by the native engine only. The command palette's "VST3 plug-ins…"
   (or nbVstOpen()) lists what the last scan found (kept in this computer's storage; Scan again looks in the Mac's
   VST3 folders, each plug-in opened in a separate process so a broken one cannot take the app down). An instrument
   becomes a new track (inst.preset 'vst3', inst.vst3 {path,uid,name,vendor,key,state}); an effect goes at the end of
   the selected track's chain ({type:'vst3',p:{...}}). The web engine passes effects through and keeps such
   instruments silent. While the engine plays, the plug-ins' states come back every 5 s into the project (so a save
   keeps them). */
const NBV={list:null,scanning:false};
try{NBV.list=JSON.parse(localStorage.getItem('audiolab-nb-vst3')||'null')}catch(e){}
try{if(typeof ND==='function'&&!FXDEF.vst3)ND('vst3',{name:'VST3 plug-in',p:{},hint:'Played by 421Thalamus, the native engine (Mac desktop app); the web engine lets the sound through untouched',desc:'A VST3 plug-in, played by 421Thalamus, the native engine',
  node:c=>{const g=c.createGain();return{in:g,out:g,set(){}}},
  draw:(g,w,h,f)=>{try{g.clearRect(0,0,w,h);g.fillStyle='rgba(255,255,255,.75)';g.font='600 13px system-ui';g.textAlign='center';g.fillText((f&&f.p&&f.p.name)||'VST3 plug-in',w/2,h/2-6);g.font='11px system-ui';g.fillStyle='rgba(255,255,255,.45)';g.fillText(NBE.on?'plays in 421Thalamus':'421Thalamus off: passes the sound through',w/2,h/2+12)}catch(e){}}})}catch(e){console.warn('AudioLab VST3 device',e)}
try{if(typeof PRESETS!=='undefined'&&!PRESETS.vst3&&PRESETS.sub)PRESETS.vst3=Object.assign(JSON.parse(JSON.stringify(PRESETS.sub)),{name:'VST3 plug-in',cat:'Plug-ins',desc:'A VST3 instrument, played by 421Thalamus, the native engine (silent in the web engine)',gain:0})}catch(e){}   /* not in the instrument browser (IBG lists its own) */
/* the web engine keeps a VST3 instrument silent (it has no sound of its own there) */
try{if(typeof synth0==='function'){const _nbS0=synth0;synth0=function(c,I,dest,p,w,dur,v){if(I&&(I.preset==='vst3'||I.nbv))return;return _nbS0.apply(this,arguments)}}}catch(e){}
function nbVstKey(){return 'v'+Date.now().toString(36)+Math.random().toString(36).slice(2,7)}
function nbVstSpec(pl){return{path:pl.path,uid:pl.uid,name:pl.name,vendor:pl.vendor||'',key:nbVstKey()}}
async function nbVstScan(){const A=nbApi();if(!A){toast('VST3 plug-ins play in the Mac desktop app only.');return null}if(NBV.scanning)return null;NBV.scanning=true;
  toast('Looking for VST3 plug-ins (this can take a minute)…');let started=false;
  try{if(!NBE.on){const r=await A.start();if(!r||!r.ok){toast('421Thalamus did not start: '+((r&&r.error)||'no answer'));return null}started=true}
    const r=await A.cmd('plugins',{});if(!r||!r.ok){toast('The plug-in scan failed: '+((r&&r.error)||'no answer'));return null}
    const L=[],bad=[];for(const b of r.bundles||[]){if(!b.ok){bad.push((b.path||'').split('/').pop()+': '+(b.error||'not loaded'));continue}for(const pl of b.plugins||[])L.push({name:pl.name,vendor:pl.vendor,uid:pl.uid,path:b.path,instrument:!!pl.instrument,effect:!!pl.effect})}
    L.sort((a,b)=>a.name.localeCompare(b.name));NBV.list={at:Date.now(),plugins:L,bad};try{localStorage.setItem('audiolab-nb-vst3',JSON.stringify(NBV.list))}catch(e){}try{nbVbSync()}catch(e){}
    toast(L.length+' VST3 plug-in'+(L.length===1?'':'s')+' found'+(bad.length?' ('+bad.length+' could not be opened)':'')+'.');return NBV.list}
  finally{NBV.scanning=false;if(started&&!NBE.on)try{await A.stop()}catch(e){}}}
function nbVstAdd(pl,asFx){if(!pl)return;try{pushUndo()}catch(e){}const spec=nbVstSpec(pl);
  if(!asFx){const t=mkTrack('inst','vst3',pl.name);t.inst.vst3=spec;t.inst.gain=0;
    const i=S.tracks.findIndex(x=>x.id===selT);S.tracks.splice(i>=0?i+1:S.tracks.length,0,t);selT=t.id}
  else{const t=S.tracks.find(x=>x.id===selT)||S.tracks[0];if(!t){toast('Select a track first.');return}t.fx=t.fx||[];t.fx.push({id:nbVstKey(),type:'vst3',on:true,p:spec});}
  try{changed(true)}catch(e){}try{renderHeaders()}catch(e){}try{renderFx()}catch(e){}
  toast(pl.name+(asFx?' added as an effect.':' added as a new instrument track.')+(NBE.on?'':' VST3 plug-ins play through 421Thalamus only: turn it on in View > Play Through 421Thalamus.'));
  if(NBE.on)nbRun(()=>nbSend(false))}
function nbVstOpen(){let m=document.getElementById('nbVst');if(m){m.remove();return}
  m=document.createElement('div');m.id='nbVst';m.className='modal';m.style.cssText='position:fixed;inset:0;display:flex;align-items:center;justify-content:center;background:rgba(0,0,0,.35)!important;z-index:9650';
  m.innerHTML='<div class="sheet" style="width:min(520px,92vw);max-height:80vh;display:flex;flex-direction:column;gap:8px;padding:16px"><b style="font-size:15px">VST3 plug-ins</b><small class="nbvi" style="opacity:.7"></small><input class="nbvq" placeholder="Search" style="padding:6px 8px"><div class="nbvl" style="overflow:auto;flex:1;min-height:120px"></div><div style="display:flex;gap:8px;justify-content:flex-end"><button class="nbvs">Scan again</button><button class="nbvc">Close</button></div></div>';
  document.body.appendChild(m);const q=m.querySelector('.nbvq'),list=m.querySelector('.nbvl'),info=m.querySelector('.nbvi');
  const paint=()=>{const L=(NBV.list&&NBV.list.plugins)||[],f=q.value.trim().toLowerCase(),sel=S.tracks.find(x=>x.id===selT);
    info.textContent=NBV.list?(L.length+' found on '+new Date(NBV.list.at).toLocaleDateString()+'. Played by 421Thalamus, the native engine only.'+(NBV.list.bad&&NBV.list.bad.length?' Not opened: '+NBV.list.bad.slice(0,3).join('; '):'')):'No scan yet: press Scan again.';
    const row=(pl,i,fx)=>'<div style="display:flex;align-items:center;gap:8px;padding:4px 0"><span style="flex:1">'+esc(pl.name)+' <small style="opacity:.6">'+esc(pl.vendor||'')+'</small></span><button data-i="'+i+'" data-fx="'+(fx?1:0)+'">'+(fx?'On '+esc(sel?sel.name:'the track'):'New track')+'</button></div>';
    const hit=L.map((pl,i)=>[pl,i]).filter(([pl])=>!f||(pl.name+' '+(pl.vendor||'')).toLowerCase().includes(f));
    const ins=hit.filter(([pl])=>pl.instrument),fxs=hit.filter(([pl])=>pl.effect||!pl.instrument);
    const inP=nbVstInProject();
    list.innerHTML=(inP.length?'<small style="opacity:.6">In this project</small>'+inP.map((x,j)=>'<div style="display:flex;align-items:center;gap:8px;padding:4px 0"><span style="flex:1">'+esc(x.sp.name||'Plug-in')+' <small style="opacity:.6">'+esc(x.where)+'</small></span><button data-w="'+j+'">Open its window</button></div>').join(''):'')+(ins.length?'<small style="opacity:.6">Instruments</small>'+ins.map(([pl,i])=>row(pl,i,false)).join(''):'')+(fxs.length?'<small style="opacity:.6">Effects</small>'+fxs.map(([pl,i])=>row(pl,i,true)).join(''):'')+(hit.length?'':'<small style="opacity:.6">Nothing to show.</small>')};
  paint();q.oninput=paint;setTimeout(()=>q.focus(),20);
  m.onclick=async e=>{const b=e.target.closest('button');if(e.target===m||(b&&b.classList.contains('nbvc'))){m.remove();return}if(!b)return;
    if(b.classList.contains('nbvs')){b.disabled=true;await nbVstScan();b.disabled=false;paint();return}
    if(b.dataset.w!=null){const x=nbVstInProject()[+b.dataset.w];if(x){b.disabled=true;await nbVstWin(x.sp);b.disabled=false}return}
    const pl=((NBV.list&&NBV.list.plugins)||[])[+b.dataset.i];if(pl){nbVstAdd(pl,b.dataset.fx==='1');m.remove()}};
  m.onkeydown=e=>{if(e.key==='Escape'){e.stopPropagation();m.remove()}}}
/* the plug-in's own window (alengine 0.9): opened by the engine on the Mac, it floats over AudioLab; the red button closes it */
function nbVstInProject(){const R=[];for(const t of S.tracks){if(t.inst&&t.inst.preset==='vst3'&&t.inst.vst3)R.push({sp:t.inst.vst3,where:t.name,t});for(const f of t.fx||[])if(f&&f.type==='vst3'&&f.p&&f.p.key)R.push({sp:f.p,where:'on '+t.name,t})}
  for(const f of S.mfx||[])if(f&&f.type==='vst3'&&f.p&&f.p.key)R.push({sp:f.p,where:'on the master',t:null});return R}
async function nbVstWin(sp){const A=nbApi();if(!A){toast('VST3 plug-ins play in the Mac desktop app only.');return}
  if(!NBE.on){toast('Turn on View > Play Through 421Thalamus first: the engine opens the plug-in\'s window.');return}
  if(!NBE.ready){toast('421Thalamus is still starting.',{settings:'audio'});return}
  let r=await A.cmd('editor',{key:sp.key,action:'open',inapp:true});   /* task NB N1 part 3: inside the app (alengine 0.52); an older engine opens its floating window */
  if(r&&!r.ok&&/not loaded/.test(r.error||'')){await nbRun(()=>nbSend(true));r=await A.cmd('editor',{key:sp.key,action:'open',inapp:true})}
  if(!r||!r.ok){toast((sp.name||'The plug-in')+': '+((r&&r.error)||'its window did not open')+'.');return}
  if(r.inApp&&typeof nbPfShow==='function')nbPfShow(sp,r)}
function nbVstWinSel(){const L=nbVstInProject(),x=L.find(y=>y.t&&y.t.id===selT)||(L.length===1?L[0]:null);
  if(!x){toast(L.length?'Select the track with the plug-in first (or use View > VST3 Plug-ins…).':'No VST3 plug-in in this project.');return}nbVstWin(x.sp)}
window.nbVstWin=nbVstWin;window.nbVstWinSel=nbVstWinSel;
try{if(nbApi()&&typeof SCA!=='undefined'&&typeof SCM!=='undefined'&&!SCM.has('nb.vst3win')){SCA.push({id:'nb.vst3win',g:'help',l:'Open the plug-in\'s window',d:'the VST3 plug-in on the selected track (421Thalamus)',ic:'M4 4h16v16H4zM4 8h16',run:()=>nbVstWinSel()});SCM.set('nb.vst3win',SCA[SCA.length-1])}}catch(e){}
/* the plug-ins' states back into the project (the engine answers only for instances it plays) */
async function nbVstStates(){const A=nbApi();if(!A||!NBE.on||!NBE.ready)return 0;let n=0;const specs=[];
  for(const t of S.tracks){if(t.inst&&t.inst.preset==='vst3'&&t.inst.vst3)specs.push(t.inst.vst3);for(const f of t.fx||[])if(f&&f.type==='vst3'&&f.p&&f.p.key)specs.push(f.p)}
  for(const f of S.mfx||[])if(f&&f.type==='vst3'&&f.p&&f.p.key)specs.push(f.p);
  if(!specs.length)return 0;const r=await A.cmd('plugstate',{});const st=r&&r.ok&&r.states||{};
  for(const sp of specs){const x=st[sp.key];if(x&&x.state&&x.state!==sp.state){sp.state=x.state;n++}}return n}
setInterval(()=>{if(NBE.on&&NBE.ready&&!NBE.busy)nbRun(()=>nbVstStates())},5000);
window.nbVstOpen=nbVstOpen;
try{if(nbApi()&&typeof SCA!=='undefined'&&typeof SCM!=='undefined'&&!SCM.has('nb.vst3')){SCA.push({id:'nb.vst3',g:'help',l:'VST3 plug-ins…',d:'add a VST3 instrument or effect (played by 421Thalamus, the native engine)',ic:'M4 4h16v16H4z',run:()=>nbVstOpen()});SCM.set('nb.vst3',SCA[SCA.length-1])}}catch(e){}
/* the performance report (task LT H14's hook): the engine's own numbers, read every 2 s while it is on */
NBE.st=null;setInterval(()=>{const A=nbApi();if(NBE.on&&NBE.ready&&A)A.cmd('status').then(r=>{if(r&&r.ok!==false)NBE.st=r;try{nbVbRefresh()}catch(e){}}).catch(()=>{});else NBE.st=null},2000);
try{window.NB_HOOKS=window.NB_HOOKS||{};window.NB_HOOKS.report=()=>{if(!NBE.on)return 'off (the web engine plays)';const s=NBE.st;if(!s)return 'on, no numbers yet';const r=+s.rate||0,b=+s.buffer||0,blk=r&&b?b/r*1e6:0,f=x=>Math.round(x*10)/10;
  return['on'+(s.playing?', playing':', stopped'),'output '+(s.device||'?')+(s.exclusive?' (exclusive)':''),r+' Hz, buffer '+b+' frames ('+f(blk/1000)+' ms)','render '+f(+s.renderAvgMicroseconds||0)+' µs a block avg, worst '+f(+s.renderWorstMicroseconds||0)+' µs'+(blk?' (load '+f(100*(+s.renderAvgMicroseconds||0)/blk)+' %, worst '+f(100*(+s.renderWorstMicroseconds||0)/blk)+' %)':''),'underruns/overloads '+(+s.overloads||0),'latency '+(+s.latencyFrames||0)+' frames','callbacks '+(+s.callbacks||0),'automation lanes in the engine '+(+s.autoLanes||0)].concat(NBX.last?['last export '+NBX.last.frames+' frames at '+NBX.last.rate+' Hz in '+f(+NBX.last.renderMs||0)+' ms ('+NBX.last.realtime+'× real time)']:[])}}catch(e){}
/* --- export through the native engine (task NB, alengine 0.11 'bounce'). While the native engine is on, File > Export
  (the mix; stems stay on the web engine for now) is rendered by the engine: a fresh copy of the project (the scene as it
  is now, with the automation lanes) offline on its own thread, faster than real time, then handed to the Export dialog's
  own steps (limiter, dither, normalising, WAV/FLAC/MP3, the report) as an AudioBuffer. Playback stops while it renders.
  The file starts on the beat (the engine cuts its delay compensation's lead). VST3 plug-ins render at the device's
  rate (they stay loaded, the same instances): another export rate is then converted by the browser. A tempo map (bpm
  changes in the song), stems, or an engine error: the web engine renders as before (the error is named). */
const NBX={busy:false,last:null};
function nbBounceOk(b0,b1,only){try{return !!(NBE.on&&NBE.ready&&!only&&nbApi()&&nbApi().bounce&&Math.abs(secSpan(b0,b1)-(b1-b0)*60/S.bpm)<1e-3)}catch(e){return false}}
async function nbBounce(sr,b0,b1,tail,prog){const A=nbApi();await NBE.q;const sc=nbScene();
  const vst=sc.scene.nodes.some(n=>(n.inst&&n.inst.preset==='vst3')||(n.fx||[]).some(f=>f.type==='vst3'))||(sc.scene.masterFx||[]).some(f=>f.type==='vst3');
  const rate=vst&&ctx?ctx.sampleRate:sr;let auto='[]';try{auto=JSON.stringify(nbAutoList())}catch(e){}
  const off=A.on(e=>{if(e&&e.ev==='bounce'&&prog)try{prog(Math.min(.99,+e.done||0),null)}catch(x){}});
  const cw=setInterval(()=>{if(EXCANCEL)A.cmd('bouncecancel').catch(()=>{})},150);
  NBX.busy=true;let r;try{r=await A.bounce(sc.scene,sc.bufs,{from:b0,to:b1,tail:tail||0,rate,auto})}finally{clearInterval(cw);off();NBX.busy=false;NBE.last={on:false,pass:-1}}
  if(r&&r.cancelled||EXCANCEL)throw new Error('cancelled');
  if(!r||!r.ok)throw new Error('421Thalamus could not export ('+((r&&r.error)||'no answer')+')');
  for(const b of sc.bufs)NBE.sentKeys.add(b.key);
  let buf=new AudioBuffer({numberOfChannels:2,length:Math.max(1,r.L.length),sampleRate:r.rate});buf.copyToChannel(r.L,0);buf.copyToChannel(r.R,1);
  if(r.rate!==sr){const oc=new OfflineAudioContext(2,Math.max(1,Math.round(r.L.length*sr/r.rate)),sr),x=oc.createBufferSource();x.buffer=buf;x.connect(oc.destination);x.start(0);buf=await oc.startRendering()}
  NBX.last={at:Date.now(),frames:r.frames,rate:r.rate,renderMs:r.renderMs,realtime:r.realtime,skipped:r.skipped||[],vst};
  const sk=[...new Set((r.skipped||[]).map(s=>s.replace(/^device /,'').replace(/^instrument /,'').replace(/ \(track [^)]*\)$/,'')))];
  toast('Rendered by 421Thalamus'+(r.realtime?' ('+r.realtime+'× real time)':'')+(sk.length?'; not yet native, left out: '+sk.slice(0,6).join(', '):'')+'.');
  return buf}
try{const _nbRMC=renderMixChunked;renderMixChunked=async function(sr,b0,b1,tail,lim,only,prog,fastMode){
  if(EXR&&nbBounceOk(b0,b1,only)){try{return await nbBounce(sr,b0,b1,tail,prog)}catch(e){if(e&&e.message==='cancelled')throw e;console.warn('AudioLab native export',e);toast(e.message+'; the web engine renders it instead.')}}
  return _nbRMC.apply(this,arguments)}}catch(e){}
/* the app's name and number (the user, 30 Nov 07:36): "AudioLab Pro Developer Release 0.387" (the Electron app) and "AudioLab Pro
   Native Test 0.387" (the native test app; "Test" stays until the user confirms VST3 on his Mac). The shell says which app it is
   (audiolabDesktop.appName, desktop/main.js); the window title, Settings' version line, the About window and the update window
   show the name and VERSION. The browser keeps "AudioLab Pro". */
const NBN={name:null};
async function nbAppName(){const D=window.audiolabDesktop;if(!D)return null;if(NBN.name)return NBN.name;let n=null;try{n=D.appName?await D.appName():null}catch(e){n=null}
  NBN.name=n&&/AudioLab|Fortuan/.test(n)?String(n).replace(/^AudioLab Pro/,'Fortuan Pro'):'Fortuan Pro Developer Release';return NBN.name}
function nbNameFix(){const n=NBN.name;if(!n)return;const full=/Fortuan 4[-:]2[-:]1 Alpha/i.test(n)?'Fortuan 4:2:1 ('+VERSION+') Alpha':n+' '+VERSION;/* task RN: the one app's title */
  if(!/·/.test(document.title)&&document.title!==full)document.title=full;
  const g=document.getElementById('genVer');if(g&&/^Fortuan 4:2:1 v/.test(g.textContent))g.textContent=g.textContent.replace(/^Fortuan 4:2:1 v[\d.]+/,full);
  const a=document.querySelector('#splash .abS');if(a&&!a.dataset.nb){a.dataset.nb=1;a.textContent=a.textContent.replace(/Version [\d.]+/,full)}
  const u=document.querySelector('#updDlg .updh b');if(u&&u.textContent==='Updates')u.textContent='Updates: '+full}
nbAppName().then(n=>{if(!n)return;nbNameFix();
  /* the About and update windows are added straight to body; Settings fills its version line when it opens; nothing heavier */
  try{new MutationObserver(()=>nbNameFix()).observe(document.body,{childList:true})}catch(e){}
  try{const _osN=openSettings;openSettings=function(){const x=_osN.apply(this,arguments);try{nbNameFix()}catch(e){}return x}}catch(e){}}).catch(()=>{});
/* task NB, recording (alengine 0.12; 0.16: the user's H22 picks R1 R6 R7 R8, 30 Nov 21:35): while the native engine plays,
   armed audio tracks record through the engine's input (the input named like the one chosen in Settings, else the Mac's
   default input; Settings' Left/Right/Stereo choice). Like lane J's web recording (task LT H22): the take shows at once
   and its waveform grows (peak blocks from the engine, drawn into lane J's red take box through ltRecDraw); dropouts, a
   slow disk, no input for a second and a lost input count on the Record button (lane J's LTRE) and never stop the take;
   recording goes on past the song's end; with the loop on, one take keeps every pass and its clip plays the last full
   pass (as lane J's). R1: each take is a 32-bit float WAV at the project's rate written to disk while it records
   (<settings folder>/Recordings), so a crash loses nothing: the next start offers to put such takes back. MIDI
   recording and the web path stay as they are; if the engine cannot record, the browser records as before. */
const NBR={on:false,ready:null,k:new Map(),cnt:{drop:0,disk:0,stall:0,input:0},names:[]};
async function nbInName(){try{if(!UI.inDev)return'';const ds=await navigator.mediaDevices.enumerateDevices();const d=ds.find(x=>x.kind==='audioinput'&&x.deviceId===UI.inDev);return d&&d.label||''}catch(e){return''}}
/* where a take that starts at 'beat' sits: lane J's geometry (song seconds; with the loop on, passes after the loop's end) */
function nbRecGeo(beat){const Bs=Math.max(0,beat),sA=secOf(loopA()),sB=secOf(loopB()),L=sB-sA;
  return{Bs,sBs:secOf(Bs),s0:beat>=0?secOf(beat):beat*60/S.bpm,sA,sB,L,lp:!!(S.loop&&!play.past&&L>0.05&&Bs<loopB()-1e-6)}}
/* peak blocks from the engine ({"ev":"rec"}): drawn into small tiles per pass (as lane J's ltRecIn), the problems counted */
function nbRecIn(e){if(!NBR.on)return;const B=256;
  for(const q of e.takes||[]){const t=S.tracks.find(x=>String(x.id)===q.id);if(!t||!q.pk)continue;let k=NBR.k.get(q.id);
    if(!k||k.n!==q.n){k={t,n:q.n,sr:+q.rate||48000,G:nbRecGeo(+q.beat||0),passes:new Map(),cur:0};NBR.k.set(q.id,k)}
    const G=k.G,nb=q.pk.length>>1;
    for(let j=0;j<nb;j++){const s=G.s0+(q.b0+j)*B/k.sr;if(s<G.sBs)continue;let p=0,rel=s-G.sBs;if(G.lp&&s>=G.sB){p=1+Math.floor((s-G.sB)/G.L);rel=s-G.sB-(p-1)*G.L}
      let P=k.passes.get(p);if(!P){P={org:p?loopA():G.Bs,tiles:[]};k.passes.set(p,P)}
      const col=Math.floor(rel*k.sr/B),ti=col>>10,x=col&1023;let T=P.tiles[ti];
      if(!T){T=document.createElement('canvas');T.width=1024;T.height=40;T._g=T.getContext('2d');T._g.fillStyle='rgba(255,236,236,.92)';P.tiles[ti]=T}
      const a=parseInt(q.pk.substr(2*j,2),16)/255,h=Math.max(1,a*38);T._g.fillRect(x,20-h/2,1,h);if(p>k.cur)k.cur=p;
      try{LTR.lastB=P.org+(col+1)*B/k.sr*S.bpm/60}catch(x){}}}
  nbRecCount(e)}
function nbRecCount(e){if(typeof ltErrAdd!=='function')return;const nm=NBR.names[0]||'the input';
  for(const kd of['drop','disk','stall','input']){const v=+e[kd]||0;while(NBR.cnt[kd]<v){NBR.cnt[kd]++;ltErrAdd(kd,kd==='stall'?nm:kd==='input'?nm+' disconnected':'')}}}
try{const A=nbApi();if(A&&A.on)A.on(e=>{if(e&&e.ev==='rec')nbRecIn(e)})}catch(e){}
/* task NB RL3 (2 Dec): while the native engine records, the dropouts on the Record button are the ENGINE's (xruns it sends,
   nbRecCount). Lane J's poll also reads the browser's own output (its underrun counter and clock check); in native mode that
   output is muted and is not what is heard or recorded, and on a slow machine it underruns by itself (67 false dropouts on
   GitHub's runner). So while NBR.on the browser counters' baselines move along with them: only the engine's count adds up. */
try{const _epN=ltErrPoll;ltErrPoll=function(){if(NBR.on&&typeof LTRE!=='undefined'){LTRE.d0=CPU.drop||0;LTRE.u0=urNow()}return _epN.apply(this,arguments)}}catch(e){}
try{const _rdN=ltRecDraw;ltRecDraw=function(g,t,y){const k=NBR.on&&t&&NBR.k.get(String(t.id));if(!k)return _rdN.apply(this,arguments);
  const P=k.passes.get(k.cur);if(!P||!P.tiles.length)return;const pxc=256/k.sr*S.bpm/60*V.ppb,x0=X0+(P.org-V.x)*V.ppb,b=curDisp(),a=k.cur?loopA():k.G.Bs;
  g.save();g.beginPath();g.rect(X0+(a-V.x)*V.ppb,y+2,Math.max(0,(b-a)*V.ppb),V.th-5);g.clip();g.imageSmoothingEnabled=true;
  for(let i=0;i<P.tiles.length;i++){const T=P.tiles[i];if(!T)continue;const x=x0+i*1024*pxc,w=1024*pxc;if(x>X0+arrW||x+w<X0)continue;g.drawImage(T,x,y+5,w,V.th-11)}g.restore()}}catch(e){}
try{const _rsN=recStart;recStart=function(){const A=nbApi(),aud=S.tracks.filter(t=>t.arm&&t.kind==='audio'),self=this,args=arguments;
  if(!(NBE.on&&NBE.ready&&A&&A.record&&aud.length&&!REC.on&&!NBR.on))return _rsN.apply(self,args);
  const ch=UI.inCh==='r'?[1]:UI.inCh==='l'?[0]:[0,1];NBR.on=true;NBR.k.clear();NBR.cnt={drop:0,disk:0,stall:0,input:0};NBR.names=aud.map(t=>t.name);
  /* task NB (10 Dec): 'record on' goes through the engine's command queue (nbRun), after a Stop still waiting there or not yet
     sent by nbTick: sent past them, the engine was still playing the last play and began a stray tiny take there (a second
     clip about 4 s after Stop on a busy machine, the packaged-app check's Pre-roll R4) */
  if(!play.on&&NBE.last&&NBE.last.on){NBE.last={on:false,pass:NBE.starts};nbRun(()=>A.cmd('stop'))}
  NBR.ready=nbInName().then(name=>nbRun(()=>A.record({on:true,name,project:String(S.name||''),tracks:aud.map(t=>({id:String(t.id),name:String(t.name||''),ch}))}).catch(e=>({ok:false,error:String(e&&e.message||e)})))).catch(e=>({ok:false,error:String(e&&e.message||e)}));
  NBR.ready.then(r=>{const ok=r&&r.ok;if(ok&&!NBR.on)return;   /* stopped before the engine was ready: recStop ends it */
    if(!ok){NBR.on=false;toast('421Thalamus could not record ('+((r&&r.error)||'no answer')+'): the browser records instead.')}
    const hide=ok?aud.map(t=>[t,t._mic]):[];for(const[t]of hide)t._mic=null;   /* the engine records these, not the browser */
    try{_rsN.apply(self,args)}finally{for(const[t,m]of hide)t._mic=m}
    /* lane J's R7 start marks a track without a browser input as "has no input": these record in the engine */
    try{if(ok&&typeof LTRE!=='undefined'){for(const[t]of hide){const i=LTRE.ls.findIndex(x=>x.indexOf(t.name+' has no input')===0);if(i>=0){LTRE.ls.splice(i,1);LTRE.err=Math.max(0,LTRE.err-1)}}ltErrShow()}}catch(e){}});
  return undefined}}catch(e){}
/* one clip per take, placed like lane J's ltRecBuild: from the beat that was heard; with the loop on, the last full pass */
function nbRecClip(t,k){const G=nbRecGeo(k.beat),sr=k.rate,i0=Math.max(0,Math.ceil((G.sBs-G.s0)*sr)),n=k.L.length-i0;if(n<sr*.05)return null;
  const L=k.L.subarray(i0),R=k.R.subarray(i0);let mono=true;for(let i=0;i<n;i+=7)if(L[i]!==R[i]){mono=false;break}
  ensureCtx();const buf=ctx.createBuffer(mono?1:2,n,sr);buf.copyToChannel(L,0);if(!mono)buf.copyToChannel(R,1);
  const eL=G.sBs+n/sr;let start=G.Bs,len=beatOf(eL)-G.Bs,off=0,pass=0,passes=1;
  if(G.lp&&eL>G.sB+.01){passes=1+Math.ceil((eL-G.sB)/G.L-1e-9);const K=Math.floor((eL-G.sB)/G.L+1e-6);
    if(K>=1){start=loopA();len=loopB()-loopA();off=(G.sB+(K-1)*G.L-G.sBs)*S.bpm/60;pass=K}else len=loopB()-G.Bs}
  const C=mkClip({start,len:Math.max(1/16,len),off,name:t.name+' take',buf:addBuf(buf),dur:buf.duration,gain:0,fi:0,fo:0,ltPass:pass});t.clips.push(C);
  /* R2 take lanes (lane J's v0.434 design, the same call as its ltRecEnd): every pass becomes a take lane under the track,
     pass k (1..n) starts at o+(k-1)*L in the take's audio (beats); only once a full pass exists, as the web engine does */
  if(G.lp&&passes>1&&pass>=1){C.ltLoop={a:loopA(),L:G.L*S.bpm/60,o:(G.sB-G.sBs)*S.bpm/60,n:pass};try{if(typeof LT_HOOKS!=='undefined'&&LT_HOOKS.takeLanes)LT_HOOKS.takeLanes(t,C)}catch(e){}}
  return passes}
try{const _rpN=recStop;recStop=async function(){const was=NBR.on;if(!was)return _rpN.apply(this,arguments);
  const A=nbApi();let r;try{await NBR.ready;r=await A.record({on:false})}catch(e){r={ok:false,error:String(e&&e.message||e)}}   /* the take ends at Stop */
  if(r&&r.ok)nbRecCount(r);
  let cap=null,res;const _t=toast;toast=function(m){if(cap===null&&/^Nothing was recorded\./.test(String(m))){cap=String(m).replace(/^Nothing was recorded\./,'');return}return _t.apply(this,arguments)};
  try{res=await _rpN.apply(this,arguments)}finally{toast=_t;NBR.on=false;NBR.k.clear()}
  if(!r||!r.ok){toast('421Thalamus\'s recording failed: '+((r&&r.error)||'no answer')+(cap||''));return res}
  let made=0,first=true,passes=1;
  for(const k of r.takes||[]){const t=S.tracks.find(x=>String(x.id)===k.id);if(!t||!k.L||!k.L.length||!(k.rate>0))continue;
    if(first){pushUndo();first=false}const p=nbRecClip(t,k);if(p){made++;passes=Math.max(passes,p)}}
  if(made)changed(true);
  toast((made?'Recorded '+made+' audio take'+(made>1?'s':'')+' through 421Thalamus.':'Nothing was recorded.')+(passes>1?' '+passes+' loop passes: each is a take lane under the track, the last full pass plays. Drag across a take lane to use that part, click it to use all of it.':'')+(r.fromDisk?' The engine had stopped: the takes were read back from the disk.':'')+(cap||''));
  return res}}catch(e){}
/* R1: takes a crash left on disk, offered once at start: Put back adds each to its track (same id and name) or a new audio track */
async function nbRecRecover(){const A=nbApi();if(!A||!A.recList)return;let r;try{r=await A.recList()}catch(e){return}const L=r&&r.takes||[];if(!L.length)return;
  const nm=[...new Set(L.map(k=>k.name||'Audio'))].slice(0,3).join(', '),sec=Math.round(L.reduce((a,k)=>a+k.frames/k.rate,0));
  const put=async()=>{let made=0,first=true;for(const k of L){let b;try{b=await A.recLoad(k.wav)}catch(e){b=null}if(!b||!b.ok||!b.L||!b.L.length)continue;
      let t=S.tracks.find(x=>String(x.id)===k.id&&x.kind==='audio'&&x.name===k.name);if(first){pushUndo();first=false}
      if(!t){t=mkTrack('audio',null,'Recovered: '+(k.name||'take'));S.tracks.push(t)}
      const G=nbRecGeo(k.beat),sr=b.rate||k.rate,i0=Math.max(0,Math.ceil((G.sBs-G.s0)*sr)),n=b.L.length-i0;if(n<sr*.05)continue;
      ensureCtx();const buf=ctx.createBuffer(2,n,sr);buf.copyToChannel(b.L.subarray(i0),0);buf.copyToChannel(b.R.subarray(i0),1);
      t.clips.push(mkClip({start:G.Bs,len:buf.duration*S.bpm/60,name:(k.name||'Audio')+' take (recovered)',buf:addBuf(buf),dur:buf.duration,gain:0,fi:0,fo:0}));made++}
    if(made){changed(true);toast('Put back '+made+' recorded take'+(made>1?'s':'')+'.')}else toast('The recorded takes could not be read.')};
  const forget=()=>{for(const k of L)try{A.recForget(k.wav)}catch(e){}};
  const c=notify({text:(L.length===1?'A recorded take':L.length+' recorded takes')+' from a session that ended unexpectedly '+(L.length===1?'was':'were')+' found ('+nm+', '+(sec>=60?Math.floor(sec/60)+' min '+(sec%60)+' s':sec+' s')+').',kind:'warn',keep:true,action:{label:'Put back',run:put}});
  try{const x=c&&c.el&&c.el.querySelector('button.x');if(x)x.addEventListener('click',forget)}catch(e){}}
setTimeout(()=>{try{nbRecRecover()}catch(e){}},5000);
/* task NB, live notes (alengine 0.13; the user's first VST3 test, 30 Nov 17:42: keys gave no sound from Phase Plant): while
   the native engine is on, every key played live (the QWERTY piano, the on-screen piano, Pads, a MIDI keyboard, Push, the
   piano roll's audition) on an instrument track goes to the engine, fire and forget, applied at its next callback, stopped
   or playing; pitch bend and controllers too. The web voice is not started then (the engine plays the track). With the
   engine off nothing changes. */
function nbLiveOk(t){const A=nbApi();return!!(NBE.on&&NBE.ready&&A&&A.live&&t&&t.inst&&t.kind!=='group'&&t.kind!=='return')}
try{const _voN=voiceOn;voiceOn=function(t,p,v){if(!nbLiveOk(t))return _voN.apply(this,arguments);
  const A=nbApi(),n=String(t.id),pp=Math.max(0,Math.min(127,Math.round(p)));A.live({n,t:'on',p:pp,v:Math.max(.01,Math.min(1,v||.85))});
  let done=false;return{off(){if(done)return;done=true;try{A.live({n,t:'off',p:pp})}catch(e){}},nb:true}}}catch(e){}
try{const _ccN=ccLive;ccLive=function(k,v){const r=_ccN.apply(this,arguments);try{const A=nbApi();if(NBE.on&&NBE.ready&&A&&A.live){
  const ts=(typeof liveTracks==='function'?liveTracks():[]).filter(nbLiveOk);
  for(const t of ts){const n=String(t.id);if(String(k)==='pb')A.live({n,t:'bend',v:Math.max(-1,Math.min(1,(+v||0)*2-1))});
    else if(String(k)==='at')A.live({n,t:'press',v:+v||0});else if(/^\d+$/.test(String(k)))A.live({n,t:'cc',p:+k,v:+v||0})}}}catch(e){}return r}}catch(e){}
/* task NB, nothing covers Settings (the user, 30 Nov 17:46 and 17:51: the VST3 window and the mixer floated over Settings):
   while Settings or another full sheet (.modal) is open, the page's own floating panels that were on screen above it
   (the mixer, the piano roll window, the keyboard piano, floating devices, the notifications) are put just below it,
   and the native engine's plug-in windows are hidden; when the last sheet closes everything goes back as it was.
   Menus and tooltips opened from inside Settings are not touched. Nothing is greyed out or blocked. */
const NBZ={on:false,low:[],t:0};
function nbSheetOpen(){for(const m of document.querySelectorAll('.modal'))if(!m.hidden&&getComputedStyle(m).display!=='none')return m;return null}
function nbZSync(){const m=nbSheetOpen(),on=!!m;if(on===NBZ.on)return;NBZ.on=on;
  if(on){const z=parseInt(getComputedStyle(m).zIndex)||0;NBZ.low=[];
    for(const el of [...document.body.children,document.getElementById('ovNt')]){if(!el||el===m||el.classList.contains('modal')||el.id==='tip'||el.id==='ctxm'||el.id==='toast')continue;
      const cs=getComputedStyle(el);if(cs.display==='none'||cs.visibility==='hidden'||(cs.position!=='fixed'&&cs.position!=='absolute'))continue;
      const ez=parseInt(cs.zIndex);if(!(ez>=z))continue;NBZ.low.push([el,el.style.getPropertyValue('z-index'),el.style.getPropertyPriority('z-index')]);el.style.setProperty('z-index',String(Math.max(0,z-1)),'important')}}
  else{for(const[el,v,pr]of NBZ.low){if(v)el.style.setProperty('z-index',v,pr);else el.style.removeProperty('z-index')}NBZ.low=[]}
  const A=nbApi();if(NBE.on&&A)A.cmd('editor',{action:on?'behind':'front'}).catch(()=>{})}
try{new MutationObserver(ms=>{for(const r of ms)if(r.target.classList&&r.target.classList.contains('modal')){clearTimeout(NBZ.t);NBZ.t=setTimeout(nbZSync,0);return}}).observe(document.body,{subtree:true,attributes:true,attributeFilter:['hidden','class']})}catch(e){}
/* task NB, meters from the native engine (alengine 0.14; the user, 30 Nov 17:51: with the native engine on every meter and
   analysis view was empty, they listen to the web engine). The engine measures and sends one line about 60 times a second:
   per track (after its fader and pan) peak and RMS per channel and correlation; on the master the same plus true peak and
   LUFS, and the samples it played. The source switch is the analyser itself: while the engine sounds, an analyser that
   listens to a track or to the master (found by what it is connected to) answers with the engine's data: the master's
   real samples (and their spectrum: Blackman window, the analyser's own smoothing and dB range, as the browser does), a
   track's buffer rebuilt to have exactly its peak, RMS and correlation. So every meter, the mixer's stereo fields, the
   Spectrum and Stereo field views, LUFS and true peak draw with their own code, unchanged. Not yet: displays inside
   devices and a single track's spectrum (they keep the web engine's data). Engine off: nothing changes. */
const NBM={at:0,ids:[],t:new Map(),ts:new Map(),m:null,sr:48000,playing:false,L:new Float32Array(32768),R:new Float32Array(32768),w:0,tick:0,map:null,mapAt:0,lines:0,ms:0,t0:0};
function nbMIn(e){const t0=performance.now();if(e.ids)NBM.ids=e.ids;const ids=NBM.ids,n=ids.length;
  if(e.t&&e.t.length===5*n)for(let i=0;i<n;i++)NBM.t.set(ids[i],e.t.slice(5*i,5*i+5));
  /* task NB scopes (alengine 0.63, task UF3's 'NB needs'): each sounding track's last 256 frames (signed bytes of a scale) */
  if(e.ts)for(const x of e.ts){const id=ids[x[0]];if(id==null||typeof x[2]!=='string')continue;const b=atob(x[2]),f=b.length>>1,sc=(+x[1]||0)/127,L=new Float32Array(f),R=new Float32Array(f);
    for(let i=0;i<f;i++){let l=b.charCodeAt(2*i),r=b.charCodeAt(2*i+1);if(l&128)l-=256;if(r&128)r-=256;L[i]=l*sc;R[i]=r*sc}NBM.ts.set(id,{at:performance.now(),L,R})}
  NBM.m=e.m||null;NBM.sr=+e.sr||48000;NBM.playing=!!e.playing;
  if(e.s){const b=atob(e.s),f=b.length>>2,L=NBM.L,R=NBM.R;let w=NBM.w;
    for(let i=0,o=0;i<f;i++,o+=4){let l=b.charCodeAt(o)|b.charCodeAt(o+1)<<8,r=b.charCodeAt(o+2)|b.charCodeAt(o+3)<<8;if(l&32768)l-=65536;if(r&32768)r-=65536;L[w&32767]=l/32767;R[w&32767]=r/32767;w++}NBM.w=w}
  NBM.at=performance.now();NBM.tick++;NBM.lines++;if(!NBM.t0)NBM.t0=NBM.at;NBM.ms+=performance.now()-t0}
function nbMLive(){return NBE.on&&performance.now()-NBM.at<600}
/* what an analyser listens to: {id:'@m'|<track id>, c:-1 (both, as the analyser mixes them), 0 left, 1 right} */
const NBMC=new WeakMap();
try{const P=AudioNode.prototype,_cn=P.connect;P.connect=function(d,o){try{if(d&&(d instanceof AnalyserNode||d instanceof ChannelSplitterNode)&&!NBMC.has(d))NBMC.set(d,[this,o|0])}catch(e){}return _cn.apply(this,arguments)}}catch(e){}
function nbMMap(){const now=performance.now();if(NBM.map&&now-NBM.mapAt<500)return NBM.map;const M=new Map();NBM.mapAt=now;NBM.map=M;
  try{for(const[id,N]of NODES){const k=String(id);for(const x of[N.pan,N.vol])if(x)M.set(x,{id:k,c:-1});if(N.an)M.set(N.an,{id:k,c:-1});if(N.aL)M.set(N.aL,{id:k,c:0});if(N.aR)M.set(N.aR,{id:k,c:1});if(N.sp)M.set(N.sp,{id:k,c:-2})}}catch(e){}
  try{for(const x of[outBus,master,limiter])if(x)M.set(x,{id:'@m',c:-1});if(anL)M.set(anL,{id:'@m',c:0});if(anR)M.set(anR,{id:'@m',c:1})}catch(e){}
  return M}
function nbMSrc(an){const M=nbMMap();let s=M.get(an);if(s)return s.c===-2?null:s;let x=an,ch=-1;
  for(let d=0;d<4;d++){const f=NBMC.get(x);if(!f)return null;const[src,o]=f;const h=M.get(src);
    if(src instanceof ChannelSplitterNode&&!h){ch=o;x=src;continue}
    if(h){if(h.c===-2)return{id:h.id,c:o};return{id:h.id,c:ch>=0?ch:h.c}}
    if(src instanceof ChannelSplitterNode){ch=o}x=src}
  return null}
function nbMVal(s){return s.id==='@m'?NBM.m:NBM.t.get(s.id)}
/* the engine answers while it plays, and while it is stopped only when it sounds (a live key); else the web engine's data */
function nbMUse(an){if(!nbMLive())return null;const s=nbMSrc(an);if(!s)return null;const v=nbMVal(s);if(!v)return null;if(!NBM.playing&&!(v[0]>1e-6||v[1]>1e-6))return null;return s}
/* task NB GEM-blur (9 Dec): a device display's own analyser (X.an of a track's or the master's device) has no engine source, so
   in 421Thalamus it read the silent web graph (task GEM: Blur's ring never pulsed). It now answers from its track's samples (the
   master's for a master device) while the engine sounds: the track's sound after its chain, close enough for a live display. */
function nbFxaMap(){const now=performance.now();if(NBM.fxa&&now-NBM.fxaAt<500)return NBM.fxa;const M=new Map();NBM.fxaAt=now;NBM.fxa=M;
  try{for(const[id,N]of NODES){const k=String(id);if(N&&N.fxm)for(const X of N.fxm.values())if(X&&X.an)M.set(X.an,{id:k,c:-1})}}catch(e){}
  try{if(typeof MFXM!=='undefined')for(const X of MFXM.values())if(X&&X.an)M.set(X.an,{id:'@m',c:-1})}catch(e){}return M}
{const _s=nbMSrc;nbMSrc=function(an){return _s(an)||nbFxaMap().get(an)||null}}
/* task NB 1.34 (9 Dec, task GEM's Tape Stop note): the Tape Stop's platter in 421Thalamus. alengine 1.34 plays its 16-step pattern
   from the page's own params and reports [engaged, speed] in the meter line's "dr"; the platter reads X.eng and X.spd from it. */
function nbTsIn(e){if(!e||!e.dr||!NBE.on)return;for(const id in e.dr){const v=e.dr[id];if(!Array.isArray(v)||v.length!==3)continue;
  let X=null;try{X=nbTpX(id)}catch(er){}if(!X||X.spd===undefined)continue;X.eng=+v[1]>.5;X.spd=Number.isFinite(+v[2])?+v[2]:1}}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{nbTsIn(e)}catch(err){}return r}}
/* end task NB 1.34 */
/* task NB 1.35 (9 Dec, task GEM's Pitch & Formant / Pitch Correction notes): their displays in 421Thalamus. alengine 1.35 reports
   [f0 Hz, target note, ratio] in the meter line's "dr" (one report every 3 hops, as the web worklet posts). Pitch Correction: each
   report goes into the device's own handler (X.onmsg), so the detected and corrected lines and the note read-out draw with their
   own code; the web worklet's own (silent) posts are skipped while the engine reports. Pitch & Formant: the keyboard's detected note. */
const NBPS={ix:new Map(),at:0};
function nbPsT(id){let t=NBPS.ix.get(id);const now=performance.now();if(t||now-NBPS.at<500)return t;NBPS.at=now;NBPS.ix=new Map();
  try{const add=fx=>{for(const f of fx||[])if(f&&(f.type==='pshift'||f.type==='pcorr'))NBPS.ix.set(String(f.id),f.type)};for(const tr of S.tracks)add(tr.fx);add(S.mfx)}catch(e){}return NBPS.ix.get(id)}
function nbPsIn(e){if(!e||!e.dr||!NBE.on)return;for(const id in e.dr){const v=e.dr[id];if(!Array.isArray(v)||v.length!==4)continue;const t=nbPsT(id);if(!t)continue;
  let X=null;try{X=nbTpX(id)}catch(er){}if(!X)continue;const f0=+v[1]>0?+v[1]:0,tg=Number.isFinite(+v[2])?+v[2]:0,r=Number.isFinite(+v[3])?+v[3]:1,now=performance.now();
  if(t==='pcorr'){if(typeof X.onmsg!=='function')continue;if(!X._nbPs){const own=X.onmsg;X.onmsg=m=>{if(m&&m._nb||!(performance.now()-X._nbPs<400))own(m)};X._nbPs=now}X._nbPs=now;
    const n=Math.max(1,Math.min(16,v[0]|0));for(let k=0;k<n;k++)X.onmsg({f0,tg,r,_nb:1})}
  else if(f0>0){X.lastF=hz2n(f0);X.lt=now}}}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{nbPsIn(e)}catch(err){}return r}}
/* end task NB 1.35 */
/* task NB 1.36 (9 Dec, task GEM's Vocoder note 2): the Vocoder's band bars in 421Thalamus. alengine 1.36 reports the modulator's
   band levels (one number per band) in the meter line's "dr"; they go into X.m.b, where the display reads the worklet's {b}. */
const NBVC={ix:new Map(),at:0};
function nbVcT(id){const now=performance.now();if(NBVC.ix.has(id)||now-NBVC.at<500)return NBVC.ix.has(id);NBVC.at=now;NBVC.ix=new Map();
  try{const add=fx=>{for(const f of fx||[])if(f&&f.type==='vocoder')NBVC.ix.set(String(f.id),1)};for(const tr of S.tracks)add(tr.fx);add(S.mfx)}catch(e){}return NBVC.ix.has(id)}
function nbVcIn(e){if(!e||!e.dr||!NBE.on)return;for(const id in e.dr){const v=e.dr[id];if(!Array.isArray(v)||v.length<5||v.length>33||!nbVcT(id))continue;
  let X=null;try{X=nbTpX(id)}catch(er){}if(!X||!X.m)continue;X.m.b=v.slice(1).map(x=>Number.isFinite(+x)?+x:0)}}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{nbVcIn(e)}catch(err){}return r}}
/* end task NB 1.36 */
function nbMTD(an,s,a){const n=Math.min(a.length,an.fftSize);if(s.id==='@m'){const L=NBM.L,R=NBM.R,w=NBM.w;
    for(let i=0;i<n;i++){const k=(w-n+i)&32767;a[i]=s.c===0?L[k]:s.c===1?R[k]:(L[k]+R[k])/2}return n}
  {const sn=NBM.ts.get(s.id),F=sn?sn.L.length:0,v=NBM.t.get(s.id);if(F&&v&&performance.now()-sn.at<160){/* task NB scopes: the track's own samples, while fresh;
     its loudest sample carries the line's peak and none goes above it, so every meter reads the engine's peak exactly */
    const ch=(S,pk,u)=>{let o=NBM[u];if(!o||o.length<n)o=NBM[u]=new Float32Array(Math.max(n,256));let j=0,m=-1;for(let i=0;i<n;i++){const x=S[((F-n+i)%F+F)%F];o[i]=Math.max(-pk,Math.min(pk,x));if(Math.abs(x)>m){m=Math.abs(x);j=i}}if(n)o[j]=(S[((F-n+j)%F+F)%F]<0?-1:1)*pk;return o};
    const l=s.c===1?null:ch(sn.L,v[0],'sa'),r=s.c===0?null:ch(sn.R,v[1],'sb');for(let i=0;i<n;i++)a[i]=s.c===0?l[i]:s.c===1?r[i]:(l[i]+r[i])/2;return n}}
  const v=NBM.t.get(s.id),mk=(pk,rms)=>Math.min(pk,n>1?Math.sqrt(Math.max(0,(n*rms*rms-pk*pk)/(n-1))):pk);
  const aL=mk(v[0],v[2]),aR=mk(v[1],v[3]),rho=Math.max(-1,Math.min(1,v[4]||0)),q=Math.sqrt(1-rho*rho);
  for(let i=0;i<n;i++){const u=i&1?-1:1,w=i&2?-1:1;let l=aL*u,r=Math.max(-v[1],Math.min(v[1],aR*(rho*u+q*w)));if(i===0){l=v[0];r=rho<0?-v[1]:v[1]}
    a[i]=s.c===0?l:s.c===1?r:(l+r)/2}
  return n}
/* the spectrum of the master's samples as an AnalyserNode computes it (Blackman window, |X|/N, smoothing, dB) */
function nbMFFT(re,im){const n=re.length;for(let i=1,j=0;i<n;i++){let b=n>>1;for(;j&b;b>>=1)j^=b;j|=b;if(i<j){let t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t}}
  for(let len=2;len<=n;len<<=1){const a=-2*Math.PI/len,wr=Math.cos(a),wi=Math.sin(a),h=len>>1;for(let i=0;i<n;i+=len){let cr=1,ci=0;for(let k=0;k<h;k++){const p=i+k,q=p+h,xr=re[q]*cr-im[q]*ci,xi=re[q]*ci+im[q]*cr;re[q]=re[p]-xr;im[q]=im[p]-xi;re[p]+=xr;im[p]+=xi;const t=cr*wr-ci*wi;ci=cr*wi+ci*wr;cr=t}}}}
function nbMSpec(an,s){const n=an.fftSize;if(an._nbFt===NBM.tick&&an._nbFd&&an._nbFd.length===n/2)return an._nbFd;
  const re=new Float64Array(n),im=new Float64Array(n),L=NBM.L,R=NBM.R,w=NBM.w;
  for(let i=0;i<n;i++){const k=(w-n+i)&32767,x=s.c===0?L[k]:s.c===1?R[k]:(L[k]+R[k])/2,t=i/n;re[i]=x*(.42-.5*Math.cos(2*Math.PI*t)+.08*Math.cos(4*Math.PI*t))}
  nbMFFT(re,im);const h=n/2,tau=an.smoothingTimeConstant;let sm=an._nbSm;if(!sm||sm.length!==h)sm=an._nbSm=new Float32Array(h);const d=an._nbFd&&an._nbFd.length===h?an._nbFd:(an._nbFd=new Float32Array(h));
  for(let k=0;k<h;k++){const m=Math.hypot(re[k],im[k])/n;sm[k]=tau*sm[k]+(1-tau)*m;d[k]=sm[k]>0?20*Math.log10(sm[k]):-Infinity}an._nbFt=NBM.tick;return d}
try{const P=AnalyserNode.prototype,oF=P.getFloatTimeDomainData,oB=P.getByteTimeDomainData,oFF=P.getFloatFrequencyData,oBF=P.getByteFrequencyData;
  P.getFloatTimeDomainData=function(a){const s=nbMUse(this);if(!s)return oF.call(this,a);nbMTD(this,s,a)};
  P.getByteTimeDomainData=function(a){const s=nbMUse(this);if(!s)return oB.call(this,a);const t=new Float32Array(Math.min(a.length,this.fftSize));nbMTD(this,s,t);for(let i=0;i<t.length;i++)a[i]=Math.max(0,Math.min(255,Math.floor(128*(1+t[i]))))};
  P.getFloatFrequencyData=function(a){const s=nbMUse(this);if(!s||s.id!=='@m')return oFF.call(this,a);const d=nbMSpec(this,s),n=Math.min(a.length,d.length);for(let i=0;i<n;i++)a[i]=d[i]};
  P.getByteFrequencyData=function(a){const s=nbMUse(this);if(!s||s.id!=='@m')return oBF.call(this,a);const d=nbMSpec(this,s),n=Math.min(a.length,d.length),lo=this.minDecibels,k=255/(this.maxDecibels-lo);for(let i=0;i<n;i++)a[i]=Math.max(0,Math.min(255,Math.floor((d[i]-lo)*k)))}}catch(e){console.warn('AudioLab native meters',e)}
try{const A=nbApi();if(A&&A.on)A.on(e=>{if(e&&e.ev==='meters')nbMIn(e)})}catch(e){}
/* the engine's own master figures (true peak, LUFS M and S) and the cost, for other lanes and the performance report */
try{window.NB_HOOKS=window.NB_HOOKS||{};window.NB_HOOKS.meters=()=>{if(!nbMLive()||!NBM.m)return null;const m=NBM.m,db=x=>x>0?20*Math.log10(x):-Infinity;
  return{peakL:m[0],peakR:m[1],rmsL:m[2],rmsR:m[3],corr:m[4],truePeakDb:Math.max(db(m[5]),db(m[6])),lufsM:m[7],lufsS:m[8],tracks:NBM.t,playing:NBM.playing}};
  const _nbRep=window.NB_HOOKS.report;window.NB_HOOKS.report=function(){let r=_nbRep?_nbRep.apply(this,arguments):'';try{if(NBE.on&&NBM.lines){const sec=(performance.now()-NBM.t0)/1000,mt=NBE.st&&NBE.st.meters||{};
    r+=(r?'; ':'')+'meters from the engine: '+Math.round(NBM.lines/Math.max(1,sec))+' lines/s, page '+Math.round(NBM.ms/NBM.lines*1000)+' µs a line, engine '+(mt.usAvg||0)+' µs a line (hand-over '+(mt.handOverNsAvg||0)+' ns a block)'}}catch(e){}return r}}catch(e){}
/* task NB, item 4 of the user's VST3 test (30 Nov 17:44: "every scanned VST3 instrument in the instrument browser, every
   VST3 effect in the effects browser"): the last scan's plug-ins become entries of both browsers, in their own group
   "VST3 plug-ins" (search finds them by name, maker and "VST3"; the kind column says VST3), added like the built-in ones
   (double-click, Enter or Add: an instrument a new track or the replacement, an effect into the chain). Each entry is a
   browser key 'nbv<hash>'; whatever adds it, the next changed() turns it into the project's form (inst.preset 'vst3' /
   fx type 'vst3' with {path,uid,name,vendor,key}). With the engine off the entry says it plays only through the native
   engine. Item 5: a VST3 device shows the plug-in's name, maker, Open window, Bypass and the track's level, never the
   stand-in synth's knobs. */
const NBVB={inst:[],fx:[],pl:new Map(),grp:'VST3 plug-ins',col:'#8fa6c4',
  logo:['#5d7391','#2a3446','<rect x="9" y="12" width="30" height="24" rx="3" stroke-width="2.6"/><path d="M17 12V6M31 12V6M24 36v6" stroke-width="2.6"/><path d="M16 24h4l2-5 4 10 2-5h4" stroke-width="2.2"/>','VST3']};
function nbVbKey(pl){const s=(pl.path||'')+'|'+(pl.uid||pl.name||'');let h=5381;for(let i=0;i<s.length;i++)h=(((h*33)>>>0)^s.charCodeAt(i))>>>0;return'nbv'+h.toString(36)}
function nbVbEng(){return NBE.on?'Plays in 421Thalamus.':'VST3 plug-ins play only through 421Thalamus: turn it on in View > Play Through 421Thalamus.'}
function nbVbSync(){const L=(NBV.list&&NBV.list.plugins)||[];
  for(const k of NBVB.inst){delete PRESETS[k];try{delete LOGO[k]}catch(e){}}
  for(const k of NBVB.fx){for(const o of[FXDEF,NDN,VIZX,FXDESC,FXXTRA,vizHelp])try{delete o[k]}catch(e){}try{delete LOGO[k]}catch(e){}}
  for(const G of[IBG,FBG]){const i=G.findIndex(g=>g[0]===NBVB.grp);if(i>=0)G.splice(i,1)}
  NBVB.inst=[];NBVB.fx=[];NBVB.pl=new Map();if(!PRESETS.vst3||!FXDEF.vst3)return;
  for(const pl of L){if(!pl||!pl.name)continue;const k=nbVbKey(pl);if(NBVB.pl.has(k))continue;NBVB.pl.set(k,pl);const mk=(pl.vendor?pl.vendor+' · ':'')+'VST3';
    if(pl.instrument){const P=Object.assign(JSON.parse(JSON.stringify(PRESETS.vst3)),{name:pl.name,cat:'VST3',gain:0,nbv:1,vst3:{path:pl.path,uid:pl.uid,name:pl.name,vendor:pl.vendor||''}});
      Object.defineProperty(P,'desc',{get:()=>mk+' instrument. '+nbVbEng(),enumerable:true,configurable:true});PRESETS[k]=P;LOGO[k]=NBVB.logo;NBVB.inst.push(k)}
    if(pl.effect||!pl.instrument){FXDEF[k]=Object.assign({},FXDEF.vst3,{name:pl.name,p:{},nbv:1});NDN[k]=NDN.vst3;VIZX[k]=VIZX.vst3;vizHelp[k]=vizHelp.vst3;FXXTRA[k]=()=>{};
      Object.defineProperty(FXDESC,k,{get:()=>mk+' effect. '+nbVbEng(),enumerable:true,configurable:true});LOGO[k]=NBVB.logo;NBVB.fx.push(k)}}
  if(NBVB.inst.length)IBG.push([NBVB.grp,NBVB.col,NBVB.inst]);if(NBVB.fx.length)FBG.push([NBVB.grp,NBVB.col,NBVB.fx]);
  try{DSB.hay.clear()}catch(e){}try{IBLAY=null}catch(e){}}
try{nbVbSync()}catch(e){console.warn('AudioLab VST3 browser entries',e)}
/* a browser key in the project becomes the project's VST3 form (a fresh key per instance; the engine finds the plug-in by path and uid) */
function nbVbFix(){let n=0;const conv=f=>{if(!f||!FXDEF[f.type]||!FXDEF[f.type].nbv)return;const pl=NBVB.pl.get(f.type);if(!pl)return;f.type='vst3';f.p=nbVstSpec(pl);n++};
  for(const t of S.tracks){const I=t.inst;if(I&&I.nbv&&I.preset!=='vst3'&&I.vst3){const v=I.vst3,b=I.byp;for(const q of Object.keys(I))delete I[q];
      Object.assign(I,JSON.parse(JSON.stringify(PRESETS.vst3)),{preset:'vst3',gain:0,vst3:{path:v.path,uid:v.uid,name:v.name,vendor:v.vendor||'',key:nbVstKey()}});if(b)I.byp=true;n++}
    for(const f of t.fx||[])conv(f)}
  for(const f of S.mfx||[])conv(f);return n}
try{const _chNB=changed;changed=function(){try{if(NBVB.pl.size)nbVbFix()}catch(e){}return _chNB.apply(this,arguments)}}catch(e){}
try{const _cbNB=chooseIB;chooseIB=function(){const k=ib&&ib.sel,pl=k&&NBVB.pl.get(k),fx=ib&&ib.mode==='fx';const r=_cbNB.apply(this,arguments);
  if(pl&&$('#ib').hidden){try{if(nbVbFix())changed(true)}catch(e){}if(!NBE.on)toast(pl.name+(fx?' added as an effect. ':' added. ')+nbVbEng());else nbRun(()=>nbSend(false))}return r}}catch(e){}
/* task NB RL1 (the user, 1 Dec 13:09: Serum 2 added into an open song said 'Audio processing disabled'): the panel says
   'Plays in 421Brain' only when the engine reports that instance switched on (active, processing) and called
   in the last second and a half; otherwise what is wrong, in plain words, with Try again (the engine switches it off and
   on again, and the song is sent again). The status (every 2 s) refreshes the line in place. */
function nbVbRun(key,sp,on){if(!nbApi())return{t:'VST3 plug-ins play in the desktop app with 421Thalamus.'};
  if(!NBE.on)return{t:'421Thalamus is off, so this plug-in is silent (an effect lets the sound through). Turn it on in View > Play Through 421Thalamus.'};
  if(!on)return{t:'Bypassed: the sound goes past it.'};const s=NBE.st;if(!NBE.ready||!s)return{t:'Starting in 421Thalamus…'};
  const L=Array.isArray(s.plugins)?s.plugins:null;if(!L)return{t:'Plays in 421Thalamus.'};   /* an engine before 0.21 does not report it */
  const x=L.find(y=>y&&y.key===key),nm=(sp&&sp.name)||'',why=w=>({t:'Not processing yet: '+w,bad:true});
  if(!x){const sk=((NBE.info&&NBE.info.skipped)||[]).find(y=>nm&&String(y).includes(nm));return why(sk?String(sk).replace(/^plug-in /,''):'the engine has not loaded it yet (the song is sent again within a second).')}
  const tip='Instance '+x.instance+' in the engine · active '+(x.active?'yes':'no')+' · processing '+(x.processing?'yes':'no')+' · '+x.blocks+' blocks';
  if(!x.active)return Object.assign(why('the plug-in is not switched on'+(x.why?' ('+x.why+')':'')+'.'),{tip});
  if(!x.processing)return Object.assign(why(x.why||'the engine has not switched its processing on.'),{tip});
  if(s.exporting)return{t:'Paused while the export runs.',tip};
  if(!(x.idleMs>=0))return Object.assign(why('the engine has not called it yet.'),{tip});
  if(x.idleMs>1500)return Object.assign(why('the engine has not called it for '+Math.round(x.idleMs/1000)+' s.'),{tip});
  return{t:'Plays in 421Thalamus.',tip}}
function nbVbRefresh(){try{for(const el of document.querySelectorAll('[data-nbvs]')){const key=el.dataset.nbvs;if(!key)continue;let sp=null,on=true;
    for(const t of S.tracks){if(t.inst&&t.inst.vst3&&t.inst.vst3.key===key){sp=t.inst.vst3;on=!t.inst.byp}for(const f of t.fx||[])if(f&&f.type==='vst3'&&f.p&&f.p.key===key){sp=f.p;on=f.on!==false}}
    const r=nbVbRun(key,sp,on);if(el.textContent!==r.t)el.textContent=r.t;el.title=r.tip||'';const b=el.parentElement&&el.parentElement.querySelector('[data-nbvr]');if(b)b.hidden=!r.bad}}catch(e){}}
async function nbVbRetry(key){const A=nbApi();if(!A||!NBE.on||!NBE.ready){toast('Turn on View > Play Through 421Thalamus first.');return}
  const L=(NBE.st&&NBE.st.plugins)||[];let r=null;if(L.some(y=>y&&y.key===key))r=await nbRun(()=>A.cmd('plugrenew',{key}));
  NBE.sent='';await nbRun(()=>nbSend(true));try{const s=await A.cmd('status');if(s&&s.ok!==false)NBE.st=s}catch(e){}nbVbRefresh();
  const x=((NBE.st&&NBE.st.plugins)||[]).find(y=>y&&y.key===key);
  toast(x&&x.active&&x.processing?'The plug-in is switched on again in 421Thalamus.':'It is still not processing'+((r&&r.error)?': '+r.error:'')+'. Remove it and add it again, or restart 421Thalamus (View > Play Through 421Thalamus, off and on).')}
/* the device panel of a VST3 instrument or effect */
function nbVbPanel(t,sp,fxId,on){const key=sp&&sp.key,inProj=!!(key&&t&&S.tracks.includes(t)),id=esc(String(t&&t.id||'')),fi=esc(String(fxId||'inst'));
  const rs=nbVbRun(key,sp,on),st=rs.t;
  return`<div class="nbvp" style="display:flex;flex-direction:column;gap:6px;padding:8px 10px;min-width:220px;max-width:320px"><b style="font-size:13px">${esc((sp&&sp.name)||'VST3 plug-in')}</b>`
   +`<small style="opacity:.7">${esc((sp&&sp.vendor)||'Unknown maker')} · VST3 ${fxId?'effect':'instrument'}</small><small style="opacity:.6" data-nbvs="${esc(key||'')}" title="${esc(rs.tip||'')}">${esc(st)}</small>`
   +`<div style="display:flex;gap:6px;flex-wrap:wrap">${inProj?`<button data-nbvw="${id}" data-nbvf="${fi}" title="Open the plug-in's own window (421Thalamus)"${NBE.on?'':' disabled'}>Open window</button>`:''}`
   +`${inProj&&key?`<button data-nbvr="${esc(key)}" title="Switch the plug-in off and on again in the engine, and send the song again"${rs.bad?'':' hidden'}>Try again</button>`:''}`
   +`${inProj?`<button data-nbvb="${id}" data-nbvf="${fi}" aria-pressed="${!on}" class="${on?'':'on'}" title="Bypass: ${fxId?'the sound goes past the plug-in':'the instrument stays loaded but silent'}">Bypass</button>`:''}</div></div>`}
try{const _idNB=instDevHtml;instDevHtml=function(t,kn0){const I=t&&t.inst;if(!I||!(I.preset==='vst3'||I.nbv))return _idNB.apply(this,arguments);const sp=I.vst3||{},on=!I.byp;
  const lv=S.tracks.includes(t)?`<div class="pars">${ctl('kn','fx:nbv:'+t.id+':vol','Level',SPEC_VOL,()=>t.vol,v=>{try{awTouch(t,'vol',v)}catch(e){}t.vol=v;try{paintSel('hd:'+t.id)}catch(e){}changed(false)})}</div>`:'';
  return`<div class="dev nbvdev${on?'':' off'}" data-d="inst" style="--c:${t.color}"><div class="devh">${logoSvg(I.preset==='vst3'?'nbvst3':I.preset,20)}<span>${esc(sp.name||'VST3 plug-in')}</span><button data-s="browse">Change…</button></div><div class="devb" style="display:flex;align-items:center;gap:10px">${nbVbPanel(t,sp,null,on)}${lv}</div></div>`}}catch(e){}
try{LOGO.nbvst3=NBVB.logo}catch(e){}
try{const _fdNB=fxDevHtml;fxDevHtml=function(t,f,kn){const h=_fdNB.apply(this,arguments);if(!f||!(f.type==='vst3'||(FXDEF[f.type]&&FXDEF[f.type].nbv))||typeof h!=='string')return h;
  const sp=f.type==='vst3'?f.p:(NBVB.pl.get(f.type)||{}),i=h.indexOf('<div class="devb">');if(i<0)return h;const j=i+'<div class="devb">'.length;
  return h.slice(0,j)+nbVbPanel(t,sp,f.id,f.on!==false)+h.slice(j)}}catch(e){}
document.addEventListener('click',e=>{const r=e.target.closest&&e.target.closest('[data-nbvr]');if(!r)return;e.stopPropagation();r.disabled=true;nbVbRetry(r.dataset.nbvr).finally(()=>{r.disabled=false})},true);   /* task NB RL1: Try again */
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-nbvw],[data-nbvb]');if(!b)return;e.stopPropagation();
  const t=S.tracks.find(x=>String(x.id)===(b.dataset.nbvw||b.dataset.nbvb)),fid=b.dataset.nbvf;if(!t)return;
  const f=fid==='inst'?null:(t.fx||[]).find(x=>String(x.id)===fid);if(fid!=='inst'&&!f)return;
  if(b.dataset.nbvw!=null){const sp=f?f.p:t.inst&&t.inst.vst3;if(sp)nbVstWin(sp);return}
  try{pushUndo()}catch(e){}if(f)f.on=f.on===false;else t.inst.byp=!t.inst.byp;changed(true);try{renderFx()}catch(e){}},true);
/* task NB, item 6 (the user's report, 30 Nov 17:45: 'Output device: No output found' while the engine played): with the
   engine on, the performance report and Settings' read-out strip name the engine's own output device, rate and buffer */
function nbOutName(){const s=NBE.on&&NBE.st;return s&&s.device?String(s.device):''}
try{if(typeof ltpOutDev==='function'){const _loNB=ltpOutDev;ltpOutDev=function(){const n=nbOutName();if(!n)return _loNB.apply(this,arguments);const s=NBE.st;
  return'Output device (421Thalamus): '+n+(s.rate?' at '+(+s.rate/1000)+' kHz':'')+(s.buffer?', buffer '+s.buffer:'')+(s.latencyFrames?', output latency '+s.latencyFrames+' frames ('+Math.round(s.latencyFrames/(+s.rate||48000)*1000)+' ms)':'')}}}catch(e){}
try{if(typeof ST5==='object'&&ST5.tick){const _tkNB=ST5.tick;ST5.tick=function(){const r=_tkNB.apply(this,arguments);try{const n=nbOutName(),st=document.getElementById('st5Strip');if(n&&st){const s=NBE.st;
  const put=(k,v,tip)=>{const b=st.querySelector('[data-st5r="'+k+'"] span');if(b&&b.textContent!==v)b.textContent=v;if(tip){const bb=b&&b.parentNode;if(bb)bb.dataset.full=tip}};
  put('out',n.length>30?n.slice(0,29)+'…':n,n+' (421Thalamus)');if(s.rate)put('rate',(+s.rate/1000)+' kHz · native');if(s.buffer&&s.rate)put('buf',s.buffer+' smp · '+(s.buffer/s.rate*1000).toFixed(1)+' ms')}}catch(e){}return r}}}catch(e){}
/* task NB, item 6: the report names the engine's slow blocks (over half the buffer's time) and what was going on then */
try{const _rpSl=window.NB_HOOKS.report;window.NB_HOOKS.report=function(){let r=_rpSl?_rpSl.apply(this,arguments):'';try{const s=NBE.on&&NBE.st;if(s&&Array.isArray(s.slow)){
  const L=s.slow.slice(-4).map(x=>Math.round(x.us/100)/10+' ms of '+Math.round(x.budgetUs/100)/10+' ms'+(x.why&&x.why.length?' during '+x.why.join(' + '):' (nothing else going on: the plug-ins or the system)')+', '+Math.round(x.agoMs/1000)+' s ago');
  r+=(r?'; ':'')+'slow blocks in the engine: '+(s.slowBlocks||0)+(L.length?' (last: '+L.join('; ')+')':'')}}catch(e){}return r}}catch(e){}
/* task NB, input monitoring (alengine 0.17, the user's H22 pick R3, 30 Nov 21:35): with the native engine on, audio tracks
   hear their input through the engine and their own devices. A track's mode is lane J's per-track Auto / In / Off
   (t.mon 'auto' | 'in' | 'off') once it lands; until then Settings' Input monitoring (UI.inMon) means In for armed audio
   tracks, as in the web engine. Auto (tape style): heard when armed and stopped or recording, the take on playback (the
   engine decides at the sample). The browser's own monitoring of those tracks is held off meanwhile (no doubled sound).
   NB_HOOKS.monitors(t): true while the engine monitors t (for lane J's web monitoring). */
const NBMO={sig:'',ids:new Set(),busy:false,ms:0,err:''};
function nbMonMode(t){if(!t||t.kind!=='audio')return'off';const m=t.mon;if(m==='in'||m==='auto'||m==='off')return m;if(m===true)return'in';return UI.inMon&&t.arm?'in':'off'}
async function nbMonSync(force){const A=nbApi();if(!A||!A.monitor||NBMO.busy)return;const on=!!(NBE.on&&NBE.ready);
  if(!on&&!NBMO.ids.size&&!NBMO.sig)return;
  const ch=UI.inCh==='r'?[1]:UI.inCh==='l'?[0]:[0,1];
  const L=on?S.tracks.map(t=>[t,nbMonMode(t)]).filter(x=>x[1]!=='off').map(([t,m])=>({id:String(t.id),ch,mode:m,armed:!!t.arm})):[];
  const sig=on?JSON.stringify(L)+'|'+(UI.inDev||''):'';if(!force&&sig===NBMO.sig)return;
  NBMO.busy=true;NBMO.sig=sig;const was=NBMO.ids.size;
  try{const name=L.length?await nbInName():'';const r=await A.monitor({tracks:L,name});const ok=!!(r&&r.ok);
    NBMO.ids=new Set(ok?L.map(x=>x.id):[]);NBMO.ms=ok?+r.latencyMs||0:0;
    if(L.length&&!ok){const e=(r&&r.error)||'no answer';if(e!==NBMO.err)toast('421Thalamus could not play the input ('+e+').');NBMO.err=e}else NBMO.err=''}
  catch(e){NBMO.ids=new Set()}finally{NBMO.busy=false}
  if(was||NBMO.ids.size){try{if(typeof inWireAll==='function')inWireAll()}catch(e){}}}
setInterval(()=>{try{nbMonSync(false)}catch(e){}},300);
try{const _iwNB=inWire;inWire=function(t){if(t&&NBMO.ids.has(String(t.id))){const s=UI.inMon;UI.inMon=false;try{return _iwNB.apply(this,arguments)}finally{UI.inMon=s}}return _iwNB.apply(this,arguments)}}catch(e){}
try{window.NB_HOOKS=window.NB_HOOKS||{};window.NB_HOOKS.monitors=t=>!!(t&&NBMO.ids.has(String(t.id)));
  const _rpMo=window.NB_HOOKS.report;window.NB_HOOKS.report=function(){let r=_rpMo?_rpMo.apply(this,arguments):'';try{if(NBE.on&&NBMO.ids.size){const m=NBE.st&&NBE.st.monitor||{};
    r+=(r?'; ':'')+'input monitoring in the engine: '+NBMO.ids.size+' track'+(NBMO.ids.size>1?'s':'')+', about '+NBMO.ms+' ms'+(m.under||m.drop?' ('+(m.under||0)+' late inputs, '+(m.drop||0)+' frames dropped)':'')}}catch(e){}return r}}catch(e){}
/* task NB H25 step 2 (the user, 1 Dec 12:39: "the window must say which kind of update it is"). In the AudioLab Pro Native Test app the
   update window (Check for updates) shows, side by side, what is installed and what is offered: Page (index.html), Engine (alengine) with
   its protocol, App shell; one label above the buttons: PAGE UPDATE (only the page changes) or FULL UPDATE (new engine + app + page, the
   app restarts and reinstalls itself). With both, the full update is the main button and the page-only one is named as smaller, without
   the new engine. A newer page that needs a newer engine or app is offered only as the full update. About and Settings > General show the
   three versions of the running app. The feed and the decision are the shell's (desktop/native-update.js, al:nu-check). The Developer
   Release (nativeTest false) is not changed. */
const NBU={r:null,at:0,busy:false,seq:-1,key:''};
async function nbuGet(force){const D=window.audiolabDesktop;if(!D||!D.nativeUpdateCheck)return null;if(NBU.busy)return NBU.r;
  const u=(typeof UPD!=='undefined'&&UPD.r)||{},st=u.status||'';
  const pg=u.latest&&/^(available|ready|needs-app)$/.test(st)?{version:updV(u.latest),needsProtocol:+u.needsProtocol||0,minShell:st==='needs-app'?String(u.minShell||'999'):''}:null;
  const key=JSON.stringify(pg);if(!force&&NBU.r&&NBU.key===key&&Date.now()-NBU.at<60000)return NBU.r;
  NBU.busy=true;try{const o={page:pg};if(NBE.info&&NBE.info.version){o.engineVersion=String(NBE.info.version).replace(/^alengine /,'');if(NBE.info.protocol)o.protocol=+NBE.info.protocol}
    NBU.r=await D.nativeUpdateCheck(o);NBU.at=Date.now();NBU.key=key}catch(e){NBU.r=null}finally{NBU.busy=false}return NBU.r}
function nbuStyle(){if(document.getElementById('nbuCss'))return;const c=document.createElement('style');c.id='nbuCss';
  c.textContent='.nbup{margin:10px 0 4px;font-size:12px}.nbup table{width:100%;border-collapse:collapse}.nbup th,.nbup td{text-align:left;padding:3px 6px;border-bottom:1px solid rgba(127,127,127,.18)}.nbup th{font-weight:500;opacity:.65}.nbup td.nw{font-weight:600}.nbupk{font-weight:700;padding:6px 8px;border-radius:6px;margin-bottom:6px;background:rgba(127,127,127,.12)}.nbupk.full{background:rgba(255,170,40,.16)}.nbupk.page{background:rgba(80,170,255,.14)}.nbup small{display:block;opacity:.75;margin-top:4px}';document.head.appendChild(c)}
function nbuHtml(r){const d=r.decision||{},f=r.feed||{},L=r.lines||[],b=r.offered;
  const lab=d.label||(f.status==='publishing'?'A new native build ('+esc(f.tag||'')+') is still being published. Try again in a few minutes.':f.status==='error'?'The native builds could not be read ('+(f.reason==='timeout'?'GitHub did not answer in 15 s':'GitHub could not be reached')+'). Page updates still work.':'No newer engine or app: you have the newest native build.');
  return '<div class="nbupk '+(d.kind||'none')+'">'+esc(lab)+'</div><table><tr><th></th><th>Installed</th><th>Offered</th></tr>'
    +L.map(x=>'<tr><td>'+esc(x[0])+'</td><td>'+esc(x[1])+'</td><td'+(x[2]&&x[2]!==x[1]?' class="nw"':'')+'>'+esc(x[2]||'same')+'</td></tr>').join('')+'</table>'
    +(d.sub?'<small>'+esc(d.sub)+'</small>':'')+(d.kind==='full'&&b&&b.notes?'<small>'+esc(b.notes)+(b.size?' ('+(b.size/1048576).toFixed(0)+' MB)':'')+'</small>':'')}
try{const _upNB=updPaint;updPaint=function(){const ret=_upNB.apply(this,arguments);try{const dl=document.getElementById('updDlg'),D=window.audiolabDesktop;if(!dl||!D||!D.nativeUpdateCheck)return ret;
    if(!UPD.busy&&NBU.seq!==UPD.seq&&UPD.r){NBU.seq=UPD.seq;nbuGet(true).then(()=>{try{updPaint()}catch(e){}})}
    const r=NBU.r;let box=dl.querySelector('.nbup');if(!r||!r.nativeTest){if(box)box.remove();return ret}
    nbuStyle();if(!box){box=document.createElement('div');box.className='nbup';const s=dl.querySelector('.upds');s.parentNode.insertBefore(box,s)}
    box.innerHTML=NBU.busy?'<div class="nbupk">Looking for a newer native build…</div>':nbuHtml(r)+nbuIstHtml(r);
    const d=r.decision||{},cb=dl.querySelector('.cdb');if(UPD.busy||!cb)return ret;
    const B0=(k,t,p,ti)=>'<button data-up="'+k+'"'+(p?' class="pri"':'')+(ti?' title="'+esc(ti)+'"':'')+'>'+t+'</button>';
    const I=NBU.ist;if(I){cb.innerHTML=I.stage==='download'?B0('nbcancel','Cancel'):I.stage==='failed'?B0('x','Close')+B0('nbfull','Try again',1):'';return ret}
    const back=r.previous&&r.previous.path?B0('nbback','Go back to the previous app','','Opens the kept app '+(r.previous.engine?'(engine '+String(r.previous.engine).replace(/^alengine\b/i,'421Thalamus')+') ':'')+'in place of this one; this one is kept as the previous app.'):'';
    const go=cb.querySelector('[data-up="go"]');
    if(d.kind==='full'){const sp=dl.querySelector('.upds>span:last-child'),o=r.offered||{},lat=UPD.r&&UPD.r.latest?updV(UPD.r.latest):'';if(sp&&!UPD.msg)sp.textContent='Full update: engine '+o.engineVersion+', app '+String(o.shell||'').replace(/\.0$/,'')+' and page '+o.page+(d.pageOnly&&lat?'. Or only the page '+lat+', without the new engine.':'.')+' Settings and projects stay.';
      const B=(k,t,p,ti)=>'<button data-up="'+k+'"'+(p?' class="pri"':'')+(ti?' title="'+esc(ti)+'"':'')+'>'+t+'</button>';
      cb.innerHTML=B('x','Later')+(d.pageOnly&&go?B('go','Page update only','', 'Smaller: only the page changes. It does not bring the new engine '+(r.offered&&r.offered.engineVersion||'')+'.'):'')+B('nbfull','Full update (restarts)',1,'New 421Thalamus engine, app and page; the app reinstalls itself and restarts. Settings and projects stay.')+back}
    else{if(d.kind==='page'&&go)go.textContent='Page update now';if(back&&!cb.querySelector('[data-up="nbback"]'))cb.insertAdjacentHTML('afterbegin',back)}}catch(e){}return ret}}catch(e){}
/* H25 step 3: the full update installs inside the app (desktop/native-update.js al:nu-install): download with progress, size and sha256
   checked, unpacked and checked again; the app then quits (asking to save first), a small script swaps the apps and opens the new one;
   the old app is kept as '<name> (previous)' and 'Go back to the previous app' swaps them again. */
function nbuIstHtml(r){const I=NBU.ist,L=r&&r.lastInstall;let h='';
  if(I){const pc=I.size?Math.min(100,Math.round(100*(I.got||0)/I.size)):0;
    h=I.stage==='download'?'Downloading the full update: '+pc+'% ('+((I.got||0)/1048576).toFixed(0)+' of '+((I.size||0)/1048576).toFixed(0)+' MB). Your projects stay open.'
     :I.stage==='unpack'?'Checking and unpacking the new app…'
     :I.stage==='restart'?'Ready. The app now quits (save your changes if it asks), puts the new app in place, keeps this one as the previous app and opens the new one.'
     :I.stage==='failed'?'The full update stopped: '+(I.why==='checksum'?'the download does not match its checksum (nothing was installed)':I.why==='space'?'not enough free disk space':I.why==='cancelled'?'you cancelled it':I.why==='playing'?'stop playback, recording or the export first':I.why==='http'?'GitHub could not deliver the file':'')+(I.error&&I.why!=='cancelled'?' ('+I.error+')':'')+'. This app is unchanged.':'';
    return h?'<small class="nbuist" style="font-weight:600">'+esc(h)+'</small>'+(I.stage==='download'?'<progress max="100" value="'+pc+'" style="width:100%"></progress>':''):''}
  if(L&&L.at&&Date.now()-L.at<36e5*24&&!NBU.lastSeen){if(L.result==='ok')h=L.kind==='back'?'You went back to the previous app.':'Updated to engine '+(L.to&&L.to.engineVersion||'?')+'. The app you had before is kept as the previous app (Go back is below).';
    else if(/^fail/.test(L.result||''))h='The last update could not be put in place ('+L.result.replace(/^fail: /,'')+'); this app is unchanged.'}
  return h?'<small>'+esc(h)+'</small>':''}
let nbuOff=null;
async function nbuInstall(back){const D=window.audiolabDesktop,r=NBU.r||{},b=r.offered,busy=!!(play.on||REC.on||(typeof BUSYN!=='undefined'&&BUSYN>0));
  if(busy){toast('Stop playback, recording or the export first, then update.');return}
  if(!nbuOff&&D.onNativeUpdate)nbuOff=D.onNativeUpdate(x=>{if(!x||!x.stage)return;if(x.stage==='failed'&&NBU.ist&&NBU.ist.stage==='failed')return;NBU.ist=Object.assign({},NBU.ist,x);try{updPaint()}catch(e){}});
  NBU.lastSeen=true;
  if(back){const a=await D.nativeUpdateRollback({busy});if(a&&a.ok){NBU.ist={stage:'restart'};updPaint()}else toast((a&&a.error)||'Going back did not work.');return}
  NBU.ist={stage:'download',got:0,size:b.size};updPaint();
  let a=null;try{a=await D.nativeUpdateInstall({tag:b.tag,sha256:b.sha256,busy})}catch(e){a={ok:false,why:'install',error:String(e&&e.message||e)}}
  NBU.ist=a&&a.ok?{stage:'restart'}:{stage:'failed',why:a&&a.why,error:a&&a.error};updPaint()}
try{const _uaNB=updAct;updAct=async function(k){if(k==='x'&&NBU.ist&&/failed|restart/.test(NBU.ist.stage))NBU.ist=null;
  if(k==='nbcancel'){try{await window.audiolabDesktop.nativeUpdateCancel()}catch(e){}return}
  if(k==='nbback'){if(window.audiolabDesktop&&window.audiolabDesktop.nativeUpdateRollback)nbuInstall(true);return}
  if(k!=='nbfull')return _uaNB.apply(this,arguments);const D=window.audiolabDesktop,r=NBU.r||{},b=r.offered;
  if(play.on||REC.on||(typeof BUSYN!=='undefined'&&BUSYN>0)){toast('Stop playback, recording or the export first, then update.');return}
  if(!b)return;if(D&&D.nativeUpdateInstall&&r.canInstall){nbuInstall(false);return}
  window.open('https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/tag/'+encodeURIComponent(b.tag),'_blank');
  UPD.msg='The full update opens on GitHub: download '+(b.file||'the zip')+', unzip it and put the app in place of this one (right-click, Open). This app build cannot install it by itself; the next one does.';updPaint()}}catch(e){}
/* About and Settings > General: the three versions of the running Native Test app */
function nbuVers(){const r=NBU.r;if(!r||!r.nativeTest||!r.installed)return null;const I=r.installed;return[['Page',I.page],['Engine','421Thalamus '+(I.engineVersion||'?')+(I.protocol?' · protocol '+I.protocol:'')],['App shell',String(I.shell||'').replace(/\.0$/,'')]]}
setInterval(()=>{try{const D=window.audiolabDesktop;if(!D||!D.nativeUpdateCheck)return;
  if(!NBU.r&&!NBU.busy&&!NBU.tried){NBU.tried=true;nbuGet(false);return}const V=nbuVers();if(!V)return;
  for(const box of document.querySelectorAll('.abI:not([data-nbu])')){box.dataset.nbu='1';box.insertAdjacentHTML('beforeend',V.map(([a,b])=>'<div><span>'+esc(a)+'</span><span class="v">'+esc(String(b))+'</span></div>').join(''))}
  const g=document.getElementById('genVer');if(g&&!g.dataset.nbu){g.dataset.nbu='1';g.title='Page '+V[0][1]+' · '+V[1][1]+' · App shell '+V[2][1];const sp=document.createElement('small');sp.className='nbuv';sp.style.cssText='display:block;opacity:.7;font-size:11px;margin:2px 0 6px';sp.textContent=V.map(x=>x[0]+' '+x[1]).join(' · ');(g.closest('.aboutrow')||g).after(sp)}}catch(e){}},700);
/* task NB H26 step 2 (the user, 1 Dec 13:00: "a small buffer when I play on the keyboard or MIDI, the longer buffer for the playback of
   the arrangement, automatic, with a function in Settings"). With the native engine on, lane J's rows in Settings > Audio drive the
   engine's two paths (alengine 0.22 'twobuf'): Dual buffer on = the device runs at the Live buffer (128, 256 or Auto) and the song is
   rendered ahead by the Song buffer's time (Auto: 40 ms); Dual buffer off = one path, the device back at the buffer it had before.
   Live tracks = the computer keyboard's or MIDI's target and armed tracks (the engine adds listening tracks and all they feed).
   The device buffer and the paths change only while stopped, not recording, not exporting; the live tracks at any time.
   The line under Live buffer then reads the engine's own numbers (status twoBuf). */
const NBT={sig:'',ids:'',busy:false,dev0:0,err:'',on:null,n:0};
function nbTwoWant(){let pb=0;try{pb=ltPB()}catch(e){}const sr=(NBE.st&&NBE.st.rate)||(ctx?ctx.sampleRate:48000),sf=UI.buf===-1?0:(+UI.buf||0);
  return{on:pb>0&&!(NBE.on&&ltPbAuto()&&LT2.heavyA),buf:pb,ah:sf?Math.max(3,Math.min(250,Math.round(sf/sr*10000)/10)):40}}
function nbTwoIds(){const L=new Set();try{for(const t of liveTracks())L.add(String(t.id))}catch(e){}
  try{if(typeof ltMidiIn==='function'&&ltMidiIn()){const t=curT();if(t&&t.inst&&S.tracks.includes(t))L.add(String(t.id))}}catch(e){}
  for(const t of S.tracks)if(t.arm)L.add(String(t.id));return JSON.stringify([...L].sort())}
async function nbTwoSync(){const A=nbApi();if(!A||!A.cmd)return;
  if(!NBE.on||!NBE.ready){NBT.sig=NBT.ids='';NBT.dev0=0;NBT.on=null;return}
  const st=NBE.st;if(!st||NBT.busy)return;
  if(st.twoBuf&&NBT.on!==null&&!!st.twoBuf.on!==NBT.on)NBT.sig='';   /* the engine restarted (or another sender): set it up again */
  const w=nbTwoWant(),ids=nbTwoIds(),sig=w.on+'|'+w.buf+'|'+w.ah,quiet=!play.on&&!NBX.busy&&!NBR.on&&!LIVE.size;
  if(sig===NBT.sig&&ids===NBT.ids)return;if(sig!==NBT.sig&&!quiet){if(ids!==NBT.ids&&NBT.sig)return nbTwoLive(A,ids);return}
  NBT.busy=true;try{
    if(sig!==NBT.sig){const cur=+st.buffer||0;if(!NBT.dev0&&cur)NBT.dev0=cur;const want=w.on?w.buf:NBT.dev0;NBT.err='';
      if(want&&cur&&want!==cur){const o=await nbRun(()=>A.cmd('open',{uid:st.uid,rate:st.rate||ctx.sampleRate,buffer:want}));
        if(!o||o.ok===false)NBT.err='the device did not reopen: '+((o&&o.error)||'no answer');else if(o.notes&&/buffer not set/.test(o.notes))NBT.err='the device keeps '+(o.buffer||cur)+' samples';
        if(o&&o.buffer)st.buffer=o.buffer}
      const r=await nbRun(()=>A.cmd('twobuf',{on:w.on,aheadMs:w.ah,live:ids}));
      if(r&&r.ok!==false){NBT.sig=sig;NBT.ids=ids;NBT.on=w.on;NBT.n++;if(r.twoBuf)st.twoBuf=r.twoBuf}else NBT.err='the engine refused the two buffers: '+((r&&r.error)||'no answer')}
    else await nbTwoLive(A,ids,true);
  }finally{NBT.busy=false}try{ltTwoPaint()}catch(e){}}
async function nbTwoLive(A,ids,inside){if(!inside){if(NBT.busy)return;NBT.busy=true}
  try{const r=await nbRun(()=>A.cmd('twobuf',{live:ids}));if(r&&r.ok!==false){NBT.ids=ids;if(r.twoBuf&&NBE.st)NBE.st.twoBuf=r.twoBuf}}finally{if(!inside)NBT.busy=false}}
setInterval(()=>{nbTwoSync().catch(e=>console.warn('AudioLab native two buffers',e))},500);
/* task NB H29, lane J's played-track rule (LT-2): the tracks being played (armed, or the computer keyboard's track) skip the
   compensation hold and the early shift in the native engine too ('played', alengine 0.25); exports never see it */
const NBPL={ids:null,busy:false};
async function nbPlayedSync(){const A=nbApi();if(!A||!A.cmd||!NBE.on||!NBE.ready||!NBE.st){NBPL.ids=null;return}if(NBPL.busy)return;
  let L=[];try{if(UI.ltPdc!==false&&typeof liveTracks==='function')L=liveTracks()}catch(e){L=[]}
  const ids=JSON.stringify(L.map(t=>t.id));if(ids===NBPL.ids)return;NBPL.busy=true;
  try{await nbRun(()=>A.cmd('played',{ids}));NBPL.ids=ids}finally{NBPL.busy=false}}
setInterval(()=>{nbPlayedSync().catch(e=>console.warn('AudioLab native played tracks',e))},300);
/* the line under Live buffer: the engine's real paths while it plays the song */
function nbTwoLine(){const st=NBE.st,s=st&&st.twoBuf;if(!s)return null;const f=x=>Math.round(x*10)/10+' ms',sr=st.rate||48000;let a;
  if(!s.on)a='421Thalamus: Song '+f((+st.buffer||0)/sr*1000)+' for everything (Dual buffer is off'+(ltPbAuto()&&LT2.heavyA&&NBT.on===false?' for now: the live path ran out':'')+')';
  else{a='421Thalamus: Live '+f(s.live_ms)+' · Song '+f(s.playback_ms);if(s.state==='run')a+=' · '+s.rendered+(s.rendered===1?' track':' tracks')+' rendered ahead, '+s.liveNodes+' live'}
  const n=[];if(s.liveRuns)n.push('Live ran out '+s.liveRuns+(s.liveRuns===1?' time':' times'));if(s.late)n.push(s.late+' rendered '+(s.late===1?'block was':'blocks were')+' late');
  if(NBT.err)n.push(NBT.err);return a+(n.length?' — '+n.join(', '):'')}
try{const _l=ltTwoLine;ltTwoLine=function(){if(NBE.on&&NBE.ready){const t=nbTwoLine();if(t)return t}return _l.apply(this,arguments)}}catch(e){}
/* task NB H26 step 3: Auto for the native engine's two paths, in lane J's steps (LT2.pbA, LT2.heavyA): the live path ran out while
   the song played (the engine's liveRuns rose) -> after Stop the automatic Live buffer goes 128 -> 256 -> Dual buffer off for now;
   a clean minute of playing steps back. Changes only at Stop (nbTwoSync applies them while stopped). Lane J's web tick and step
   stay for the web engine. */
const NBTA={runs:-1,was:false};
function nbTwoTick(){const s=NBE.st&&NBE.st.twoBuf,on=NBE.on&&NBE.ready&&play.on&&s&&((s.on&&s.state==='run')||LT2.heavyA);
  if(!on){NBTA.was=false;return}if(!NBTA.was){NBTA.was=true;NBTA.runs=+s.liveRuns||0;LT2.runs=0;return}
  const n=+s.liveRuns||0;if(n>NBTA.runs){LT2.runs+=n-NBTA.runs;LT2.clean=0;LT2.down=false;if(ltPbAuto())LT2.up=true}
  else{LT2.clean+=1000;if(ltPbAuto()&&(LT2.pbA>128||LT2.heavyA)&&LT2.clean>=60000)LT2.down=true}NBTA.runs=n;LT2.runsLast=LT2.runs}
setInterval(()=>{try{nbTwoTick()}catch(e){}},1000);
try{const _t=ltTick;ltTick=function(){if(NBE.on&&NBE.ready)return;return _t.apply(this,arguments)}}catch(e){}
try{const _s=ltTwoStep;ltTwoStep=function(){if(!(NBE.on&&NBE.ready))return _s.apply(this,arguments);if(play.on||!ltPbAuto())return;let msg='';
  if(LT2.up){LT2.up=false;LT2.down=false;LT2.clean=0;if(LT2.pbA<256){LT2.pbA=256;msg='421Thalamus\'s live path ran out while the song played, so the automatic Live buffer went up to 256 samples. It comes back down after a clean minute.'}
    else if(!LT2.heavyA){LT2.heavyA=true;msg='The live path ran out at 256 samples too, so Dual buffer is off for now: the whole song plays at the Song buffer. A clean minute of playing turns it back on.'}}
  else if(LT2.down){LT2.down=false;LT2.clean=0;if(LT2.heavyA){LT2.heavyA=false;msg='A clean minute of playing: Dual buffer is on again.'}else if(LT2.pbA>128){LT2.pbA=128;msg='A clean minute of playing, so the automatic Live buffer came back down to 128 samples.'}}
  if(msg){try{toast(msg)}catch(e){}try{ltTwoPaint()}catch(e){}}}}catch(e){}
/* task NB H31 b: the main logo in the update window's header (the user, 2 Dec 04:57). The mark (three orbits at 3u, 5u, 7u, tilted
   0.42, turned -18 degrees, moons at 0, 240, 120 degrees = time 0, lit from the centre, depth-scaled widths D/(D - d), each moon's
   shadow on the orbits outside it; docs/fortuan-brief.md) on a tile of the theme's ground, "Fortuan" in Inter Semibold, "PRO" in
   letter-spaced JetBrains Mono in the amber unit colour. Colours: the splash's theme mapping (orbits ink, centre and inner moons sel,
   outer moon accent, unlit side bg at 60 %), from TM_HOOKS.tokens; redrawn once per theme change (TM_HOOKS.applied), never per frame. */
const NBFT={un:null};
function nbFtTok(){let t=null;try{t=window.TM_HOOKS&&TM_HOOKS.tokens?TM_HOOKS.tokens():null}catch(e){}if(t&&t.bg&&t.ink)return t;
  const cs=getComputedStyle(document.documentElement),o={};for(const k of['bg','ink','sel','accent','unit'])o[k]=(cs.getPropertyValue('--tm-'+k)||'').trim();
  if(!o.bg||!o.ink){const L=window.LOOK||{};o.bg=o.bg||cs.getPropertyValue('--bg').trim()||'#101214';o.ink=o.ink||cs.getPropertyValue('--ink').trim()||'#ececf1';o.sel=o.sel||'#f5c84c';o.accent=o.accent||'#4c8dff';o.unit=o.unit||L.unit||'#ffb547'}return o}
function nbFtMix(a,b,t){const h=x=>{x=String(x).replace('#','');if(x.length===3)x=x.replace(/./g,c=>c+c);return[0,2,4].map(i=>parseInt(x.substr(i,2),16)||0)},A=h(a),B=h(b);return'rgb('+A.map((v,i)=>Math.round(v*t+B[i]*(1-t))).join(',')+')'}
function nbFtMark(cv,px){const dpr=Math.max(1,window.devicePixelRatio||1),T=nbFtTok(),c=cv.getContext('2d');cv.width=Math.round(px*dpr);cv.height=Math.round(px*dpr);cv.style.width=cv.style.height=px+'px';
  const u=29,Q=.42,SI=Math.sqrt(1-Q*Q),R=[3*u,5*u,7*u],SZ=[.5*u,.56*u,.72*u],A0=[0,240,120],DC=3*R[2],RD=Math.PI/180,pf=Y=>DC/(DC-Y*SI),s=px*dpr*.96/(15.2*u);
  const uSel=nbFtMix(T.bg,T.sel,.6),uAcc=nbFtMix(T.bg,T.accent,.6),shd=nbFtMix(T.bg,T.ink,.62),lw=a=>Math.max(4*pf(-R[2]*Math.sin(a))*s,.9*dpr)/s;
  c.setTransform(1,0,0,1,0,0);c.fillStyle=T.bg;const r0=px*dpr*.22,W=cv.width;c.beginPath();if(c.roundRect)c.roundRect(0,0,W,W,r0);else c.rect(0,0,W,W);c.fill();
  c.translate(W/2,W/2);c.rotate(-18*RD);c.scale(s,s);c.lineCap='round';
  const orb=side=>{c.strokeStyle=T.ink;for(let i=0;i<3;i++)for(let j=0;j<60;j++){const a=(side?180:0)+j*3,b=a+3,ar=a*RD,br=b*RD,Ym=-R[i]*Math.sin((ar+br)/2);
      c.lineWidth=Math.max(4*pf(Ym)*s,.9*dpr)/s;c.beginPath();c.moveTo(R[i]*Math.cos(ar),-Q*R[i]*Math.sin(ar));c.lineTo(R[i]*Math.cos(br),-Q*R[i]*Math.sin(br));c.stroke()}
    /* each moon's shadow on every orbit outside its own, on this half */
    c.strokeStyle=shd;for(let i=0;i<3;i++){const hw=Math.asin(SZ[i]/R[i]);for(let q=i+1;q<3;q++){const m=A0[i]*RD;if((Math.sin(m)>0)!==!side)continue;
      c.lineWidth=lw(m);c.beginPath();for(let k=0;k<=8;k++){const a=m-hw+2*hw*k/8;k?c.lineTo(R[q]*Math.cos(a),-Q*R[q]*Math.sin(a)):c.moveTo(R[q]*Math.cos(a),-Q*R[q]*Math.sin(a))}c.stroke()}}};
  const moon=(i,back)=>{const a=A0[i]*RD,X=R[i]*Math.cos(a),Y=-R[i]*Math.sin(a);if((Y<-1)!==back)return;const x=X,y=Q*Y,r=SZ[i]*pf(Y);
    let ex=-Math.cos(a),ey=Q*Math.sin(a);const kph=Math.sin(a)*SI,n=Math.hypot(ex,ey);ex/=n;ey/=n;const nx=-ey,ny=ex;
    c.fillStyle=i<2?T.sel:T.accent;c.beginPath();c.arc(x,y,r,0,Math.PI*2);c.fill();c.fillStyle=i<2?uSel:uAcc;c.beginPath();
    for(let j=0;j<=36;j++){const p=Math.PI*j/36,qx=x+r*(Math.cos(p)*nx-Math.sin(p)*ex),qy=y+r*(Math.cos(p)*ny-Math.sin(p)*ey);j?c.lineTo(qx,qy):c.moveTo(qx,qy)}
    for(let j=36;j>=0;j--){const p=Math.PI*j/36;c.lineTo(x+r*(Math.cos(p)*nx-kph*Math.sin(p)*ex),y+r*(Math.cos(p)*ny-kph*Math.sin(p)*ey))}c.closePath();c.fill()};
  orb(0);for(let i=0;i<3;i++)moon(i,true);
  const sr=String(nbFtMix(T.sel,T.sel,1)).slice(4,-1);c.fillStyle='rgba('+sr+',.07)';c.beginPath();c.arc(0,0,2.2*u,0,7);c.fill();c.fillStyle='rgba('+sr+',.14)';c.beginPath();c.arc(0,0,1.5*u,0,7);c.fill();
  c.fillStyle=T.sel;c.beginPath();c.arc(0,0,.85*u,0,7);c.fill();
  orb(1);for(let i=0;i<3;i++)moon(i,false)}
function nbFtLogo(){const h=document.querySelector('#updDlg .updh');if(!h)return;let ic=h.querySelector('.cdi,.uywlogo');
  if(ic){const m=document.createElement('span');m.className='nbftm';m.innerHTML='<canvas aria-hidden="true"></canvas>';ic.replaceWith(m)}/* a new element: the app icon's late picture (uywPic) lands on the old one, no longer shown */
  const cv=h.querySelector('.nbftm canvas');if(cv)nbFtMark(cv,44);
  const d=h.querySelector(':scope>div');if(d&&!d.querySelector('.nbftw')){const w=document.createElement('span');w.className='nbftw';w.setAttribute('aria-label','Fortuan Pro');w.innerHTML='<span>Fortuan</span><i>PRO</i>';d.insertBefore(w,d.firstChild)}
  const pro=h.querySelector('.nbftw i');if(pro)pro.style.color=nbFtTok().unit||'';
  if(!NBFT.un&&window.TM_HOOKS&&TM_HOOKS.applied)NBFT.un=TM_HOOKS.applied(()=>{try{if(document.getElementById('updDlg'))nbFtLogo()}catch(e){}})}
{const st=document.createElement('style');st.textContent='.updh .nbftm{flex:none;width:44px;height:44px;display:block;border-radius:10px;overflow:hidden}.updh .nbftm canvas{display:block}.nbftw{display:flex;align-items:baseline;gap:7px;margin-bottom:2px;line-height:1}.nbftw span{font:600 17px/1 Inter,system-ui,sans-serif;color:var(--ink);letter-spacing:-.01em}.nbftw i{font:500 10.5px/1 "JetBrains Mono",ui-monospace,Menlo,monospace;font-style:normal;letter-spacing:.32em}';document.head.appendChild(st)}
try{const _uoFt=updOpen;updOpen=function(){const x=_uoFt.apply(this,arguments);try{nbFtLogo()}catch(e){}return x}}catch(e){}
/* ===== task NB H30 step 3: Echo Tape's panel ('etape', the native engine's device; the user's picks 2 Dec 05:20).
   Layout Dock (lane I's bottom dock, DD1): the echo trail fills the device; the dock holds the seven front controls
   Time, Repeats, Blend, Warmth, Drag, Cut low, Cut high; Machine, the mode switch (One, Two, Bounce, Pattern) and the
   note sit top left; More opens the tweak tray over the picture (Swing, Lean, Spread, Pulse, Smear, Fade, Tone, Duck,
   Glide, Age, Drive in, Level out, Cross feed, then the fine settings). Our own names; no other maker's. The web engine
   has no version: there the sound passes through untouched and the picture says so. ===== */
const NBET={front:['time','rep','blend','warm','drag','lowc','highc'],tweak:['swing','lean','spread','pulse','smear','fade','tone','duck','glide','age','drive','level','xfeed'],
  fine:['timeR','offset','drate','dlink','lheat','oheat','ssize','xbias','duckr','patlen'],top:['mach','note'],
  mach:[['Reel','Studio tape: smooth, a little dark, a very slow drift'],['Loop','Three-head tape echo: warm, mid-focused, the time glides like a motor'],['Worn','Old tape: dark, drifting, each repeat sinks further'],['Bucket','Analogue chip delay: darker with longer times, a chorus-like swim'],['Clean','Digital: exact repeats, no colour, crossfaded time changes'],['Grit','Lo-fi: a narrow band and a hard clip, like a radio'],['Haze','Echoes that melt into a space (smear in the loop)']],
  modes:[['One','One echo, stereo through'],['Two','Two echoes, left and right, each its own time; Cross feed mixes them'],['Bounce','Ping-pong: left, then right'],['Pattern','Up to 16 taps: drag them on the picture']],
  open:new WeakSet()};
function nbEtSecs(p,side){const bpm=Math.max(20,+S.bpm||120),sy=String(p.sync||'note').toLowerCase();let s;
  if(sy==='free')s=clamp(+(side?(p.timeR??p.time):p.time)||350,1.5,3000)/1000;
  else{const nb={'1/1':4,'1/2':2,'1/4':1,'1/8':.5,'1/16':.25,'1/32':.125,'1/64':.0625}[side?(p.noteR||p.note):p.note]||.5;s=nb*(sy==='dotted'?1.5:sy==='triplet'?2/3:1)*60/bpm}
  return Math.max(.0015,s+clamp(+p.lean||0,-100,100)/100*.25*60/bpm)}
function nbEtTaps(p){const L=Array.isArray(p.pat)&&p.pat.length?p.pat:[[8,100],[16,70],[24,50],[28,35]];return L.slice(0,16).map(q=>[+q[0]||0,clamp(+q[1]||0,0,100)])}
/* the echo trail: where each repeat lands (seconds), its level (0..1), its side (0 both, -1 left, 1 right) and its pass */
function nbEtTrail(p){const r=clamp(+p.rep||0,0,120)/100,m=p.mode||'One',E=[],bpm=Math.max(20,+S.bpm||120),pu=clamp(+p.pulse||0,-100,100)/100,acc=k=>Math.pow(10,(k%2?1:-1)*pu*6/20);
  if(m==='Pattern'){const len=clamp(+p.patlen||2,1,8)*60/bpm,T=nbEtTaps(p);for(let pass=0;pass<4;pass++){const g=Math.pow(r,pass);if(g<.02)break;T.forEach((q,i)=>E.push({t:pass*len+q[0]/16*60/bpm,l:g*q[1]/100*acc(i+1),s:0,k:pass+1}))}return{E,span:Math.max(.25,len*(r>.05?2:1))}}
  const a=nbEtSecs(p,0),b=nbEtSecs(p,1),sw=clamp(+p.swing||0,-100,100)/100;
  if(m==='Bounce'){let t=0;for(let k=1;k<=24;k++){t+=k%2?a:b;const l=Math.pow(r,k-1)*acc(k);if(l<.015)break;E.push({t:t+(k%2?0:sw*b/3),l,s:k%2?-1:1,k})}return{E,span:Math.max(1.2,Math.min(8,(a+b)*3.4))}}
  const one=(T,s)=>{for(let k=1;k<=24;k++){const l=Math.pow(r,k-1)*acc(k);if(l<.015||k*T>16)break;E.push({t:k*T+(k%2?0:sw*T/3),l,s,k})}};
  if(m==='Two'){one(a,-1);one(b,1);return{E,span:Math.max(1.2,Math.min(8,Math.max(a,b)*6.5))}}
  one(a,0);return{E,span:Math.max(1.2,Math.min(8,a*6.5))}}
function nbEtGeo(p,w,h){const m=p.mode||'One',two=m==='Two'||m==='Bounce',tr=nbEtTrail(p),L=12,R=w-12,top=34,bot=h-14,ax=two?Math.round((top+bot)/2):bot-6,amp=two?(ax-top-4):(ax-top);
  return{tr,two,L,R,top,bot,ax,amp,X:t=>L+(R-L)*Math.min(1,t/tr.span),hc:clamp(+p.highc||6000,1000,20000)}}
function nbEtCol(k,p,hc){const dk=clamp((k-1)*(+p.fade||0)/100*.22+(1-Math.log(hc/1000)/Math.log(20))*.55,0,1),a=[232,162,85],b=[96,84,72];return'rgb('+a.map((v,i)=>Math.round(v+(b[i]-v)*dk)).join(',')+')'}
function nbEtDraw(g,w,h,f){const p=f.p||{};vbg(g,w,h,'#0d0c0a');const G=nbEtGeo(p,w,h),{tr,two,ax,amp,X}=G,sm=clamp((+p.smear||0)+(+p.drag||0)*.35,0,130)/100;
  g.strokeStyle='rgba(255,255,255,.05)';g.lineWidth=1;const bpm=Math.max(20,+S.bpm||120),beat=60/bpm,step=tr.span/beat>24?beat*4:beat;
  for(let t=step;t<tr.span;t+=step){const x=Math.round(X(t))+.5;g.beginPath();g.moveTo(x,G.top-6);g.lineTo(x,G.bot);g.stroke()}
  lineH(g,ax+.5,w,'rgba(255,255,255,.16)');
  const bw=Math.max(3,Math.min(9,(G.R-G.L)/90)),bar=(x,l,s,col,a)=>{const hh=Math.max(1.5,Math.min(1.08,l)*amp);g.globalAlpha=a;g.fillStyle=col;
    if(s>0)g.fillRect(x-bw/2,ax+1,bw,hh);else g.fillRect(x-bw/2,ax-hh,bw,hh);
    if(sm>0.02){g.globalAlpha=a*.22;const tw=bw*(1+sm*5);if(s>0)g.fillRect(x+bw/2,ax+1,tw,hh*.88);else g.fillRect(x+bw/2,ax-hh*.88,tw,hh*.88)}g.globalAlpha=1};
  bar(X(0)+bw/2,1,two?-1:0,'rgba(239,234,226,.85)',1);if(two)bar(X(0)+bw/2,1,1,'rgba(239,234,226,.85)',1);
  for(const e of tr.E){if(e.t>tr.span)continue;bar(X(e.t),e.l,e.s,nbEtCol(e.k,p,G.hc),Math.max(.35,1-e.k*.05))}
  /* Drag: a wobble line under the axis, its depth and rate */
  const d=clamp(+p.drag||0,0,100)/100;if(d>0.005){const yy=G.bot+7,A=1+d*4,fr=clamp(+p.drate||.7,.1,12);g.beginPath();for(let x=G.L;x<=G.R;x+=2){const y=yy+A*Math.sin((x-G.L)/(G.R-G.L)*tr.span*fr*Math.PI*2);x===G.L?g.moveTo(x,y):g.lineTo(x,y)}g.strokeStyle='rgba(122,106,88,.8)';g.lineWidth=1.2;g.stroke()}
  if(two){txt(g,'L',4,G.top+8,'rgba(255,255,255,.35)',9);txt(g,'R',4,G.bot-2,'rgba(255,255,255,.35)',9)}
  const sy=String(p.sync||'note').toLowerCase(),tl=p.mode==='Pattern'?(clamp(+p.patlen||2,1,8)+' beats'):sy==='free'?Math.round(nbEtSecs(p,0)*1000)+' ms':(p.note||'1/8')+(sy==='dotted'?' dotted':sy==='triplet'?' triplet':'')+' · '+Math.round(nbEtSecs(p,0)*1000)+' ms';
  txt(g,tl,w-10,G.top+6,'rgba(255,255,255,.55)',10,'right');
  if(!(nbApi()&&NBE.on)){g.fillStyle='rgba(13,12,10,.72)';g.fillRect(0,h/2-22,w,40);txt(g,'Echo Tape plays in 421Thalamus only',w/2,h/2-6,'rgba(255,255,255,.85)',12,'center');
    txt(g,nbApi()?'Turn it on in View > Play Through 421Thalamus. Until then the sound passes through.':'It plays in the desktop app with 421Thalamus. Here the sound passes through.',w/2,h/2+10,'rgba(255,255,255,.5)',10,'center')}}
/* handles: Time on the first echo, Repeats on the second, Cut high at the bottom right; Pattern: every tap (sideways = place, up and down = level) */
function nbEtHnd(p,w,h){const G=nbEtGeo(p,w,h),{tr,ax,amp,X}=G,H=[];
  if(p.mode==='Pattern'){const bpm=Math.max(20,+S.bpm||120),T=nbEtTaps(p);T.forEach((q,i)=>{const x=X(q[0]/16*60/bpm),y=ax-q[1]/100*amp;
      H.push({x,y,c:'#e8a255',l:'Tap '+(i+1),v:(q[0]/16).toFixed(2)+' beat · '+Math.round(q[1])+' %',sm:1,drag:(x2,y2)=>{const P=nbEtTaps(p),t=clamp((x2-G.L)/(G.R-G.L),0,1)*tr.span,st=Math.round(t*bpm/60*16/2)*2;P[i]=[clamp(st,1,clamp(+p.patlen||2,1,8)*16),clamp(Math.round((ax-y2)/amp*100),0,100)];p.pat=P}})});return H}
  const e1=tr.E.find(e=>e.k===1&&e.s<=0)||tr.E[0],e2=tr.E.find(e=>e.k===2&&e.s<=0);
  if(e1)H.push({x:X(e1.t),y:ax-Math.min(1,e1.l)*amp,c:'#efeae2',l:'Time',v:Math.round(nbEtSecs(p,0)*1000)+' ms',sm:1,drag:x2=>{const t=clamp((x2-G.L)/(G.R-G.L),0,1)*tr.span;p.sync='free';p.time=clamp(Math.round(t*1000*10)/10,1.5,3000);if(p.mode!=='Two'&&p.mode!=='Bounce')p.timeR=p.time}});
  const yR=e2?ax-Math.min(1,e2.l)*amp:ax-amp*.5,xR=e2?X(e2.t):X((e1?e1.t:.3)*2);
  H.push({x:Math.min(G.R,xR),y:yR,c:'#e8a255',l:'Repeats',v:Math.round(+p.rep||0)+' %',sm:1,drag:(x2,y2,W,Hh,dy,p0)=>{p.rep=clamp(Math.round((+p0.rep||0)-dy*.5),0,120)}});
  H.push({x:G.L+(G.R-G.L)*Math.log(G.hc/1000)/Math.log(20),y:G.bot,c:'#b8651b',l:'Cut high',v:fmt(G.hc,'Hz'),sm:1,drag:x2=>{p.highc=Math.round(1000*Math.pow(20,clamp((x2-G.L)/(G.R-G.L),0,1)))}});
  return H}
const NBET_BASE={mode:'One',mach:'Loop',sync:'note',note:'1/8',noteR:'1/8',time:350,timeR:350,rep:35,blend:25,warm:35,wtype:'',lheat:50,oheat:0,drag:25,drate:.7,dshape:'',dlink:0,lowc:100,highc:6000,tone:0,fade:30,
  swing:0,lean:0,spread:80,offset:8,pulse:0,unlock:false,smear:0,ssize:50,splace:'After',xfeed:0,xbias:0,duck:0,duckr:300,glide:0,age:0,drive:0,level:0,patlen:2,patshape:'Flat',patpan:'Alternate'};
const nbEtP=o=>Object.assign({},NBET_BASE,o);
try{if(typeof ND==='function'&&!FXDEF.etape){
  const sel=(a)=>a.map(x=>Array.isArray(x)?x:[x,x]);
  ND('etape',{name:'Echo Tape',vw:680,grp:['Delay & space','#4cc9f0'],desc:'Tape and analogue echo: seven machines, four modes',
   hint:'Drag the first echo sideways for the time · the second echo up and down for Repeats · the dot at the bottom for Cut high · in Pattern, drag the taps',
   logo:['#e8a255','#7a3f12','<circle cx="15" cy="22" r="8" stroke-width="2.6"/><circle cx="33" cy="22" r="8" stroke-width="2.6"/><circle cx="15" cy="22" r="2" stroke-width="2"/><circle cx="33" cy="22" r="2" stroke-width="2"/><path d="M7 36h34M15 30l-2 6M33 30l2 6" stroke-width="2.4"/>','TAPE'],
   p:{time:[1.5,3000,350,'ms',1],rep:[0,120,35,'%'],blend:[0,100,25,'%'],warm:[0,100,35,'%'],drag:[0,100,25,'%'],lowc:[20,1000,100,'Hz',1],highc:[1000,20000,6000,'Hz',1],
      swing:[-100,100,0,'%'],lean:[-100,100,0,'%'],spread:[0,200,80,'%'],pulse:[-100,100,0,'%'],smear:[0,100,0,'%'],fade:[0,100,30,'%'],tone:[-6,6,0,'dB'],duck:[0,100,0,'%'],glide:[0,1500,0,'ms'],age:[0,100,0,'%'],drive:[-12,18,0,'dB'],level:[-24,12,0,'dB'],xfeed:[0,100,0,'%'],
      timeR:[1.5,3000,350,'ms',1],offset:[0,25,8,'ms'],drate:[.1,12,.7,'Hz',1],dlink:[-100,100,0,'%'],lheat:[0,100,50,'%'],oheat:[0,100,0,'%'],ssize:[0,100,50,'%'],xbias:[-100,100,0,'%'],duckr:[50,1000,300,'ms',1],patlen:[1,8,2,'n']},
   dial:NBET.front.concat(NBET.tweak,NBET.fine),
   lab:{time:'Time',rep:'Repeats',blend:'Blend',warm:'Warmth',drag:'Drag',lowc:'Cut low',highc:'Cut high',swing:'Swing',lean:'Lean',spread:'Spread',pulse:'Pulse',smear:'Smear',fade:'Fade',tone:'Tone',duck:'Duck',glide:'Glide',age:'Age',drive:'Drive in',level:'Level out',xfeed:'Cross feed',
      timeR:'Time right',offset:'Offset',drate:'Drag rate',dlink:'Drag stereo',lheat:'Loop heat',oheat:'Out heat',ssize:'Smear size',xbias:'Cross bias',duckr:'Duck release',patlen:'Pattern length'},
   init:NBET_BASE,
   sel:[['mach','Machine',NBET.mach.map(m=>m[0])],['sync','Time',[['free','Free'],['note','Note'],['dotted','Dotted'],['triplet','Triplet']]],['note','Note',['1/2','1/4','1/8','1/16','1/32','1/64']],['noteR','Note right',['1/2','1/4','1/8','1/16','1/32','1/64']],
      ['wtype','Warmth type',sel([['','Machine'],'Tape','Tube','Clip','Pump'])],['dshape','Drag shape',sel([['','Machine'],'Sine','Triangle','Square','Walk','Hold'])],['splace','Smear place',['After','Loop']],
      ['patshape','Pattern shape',['Flat','Decay','Rise','Swell','Dip','Cluster']],['patpan','Pattern pan',['Alternate','Centre','Wide','Pairs','Sweep right','Sweep left','Scatter']],['unlock','Unlock',null,'chk']],
   btn:[['kill','Kill loop','Empty the echo loop at once (a 10 ms fade)']],
   act:{kill:(f)=>{f.p.kill=(+f.p.kill||0)+1;changed(false)}},
   pre:mergePre(PRS('Basics',[['plain','Plain tape',nbEtP({})]]),PRS('Starting points',[
     ['behind','Behind the beat',nbEtP({mode:'Two',mach:'Loop',sync:'note',note:'1/2',noteR:'1/2',rep:30,warm:52,tone:-2,drag:25,lean:8,blend:28,spread:70,lowc:140,highc:5000})],
     ['whisper','Whisper pair',nbEtP({mode:'Two',mach:'Reel',sync:'note',note:'1/8',noteR:'1/4',rep:25,warm:35,drag:15,lean:6,blend:22,spread:100,smear:20,splace:'After'})],
     ['slap','Slap and smear',nbEtP({mode:'One',mach:'Bucket',sync:'free',time:110,timeR:110,rep:8,warm:50,tone:-3,drag:30,blend:30,spread:40,duck:40})],
     ['swim','Swim',nbEtP({mode:'One',mach:'Worn',sync:'dotted',note:'1/4',rep:50,warm:60,tone:-4,drag:55,blend:32,spread:80,smear:35,splace:'Loop',fade:60})],
     ['glue','Drum glue',nbEtP({mode:'One',mach:'Reel',sync:'note',note:'1/16',rep:20,warm:70,wtype:'Pump',drag:10,blend:18,spread:30,lowc:200})],
     ['falling','Falling away',nbEtP({mode:'Bounce',mach:'Haze',sync:'note',note:'1/4',noteR:'1/8',rep:62,warm:30,tone:-2,drag:20,blend:30,spread:100,duck:60,smear:55,splace:'Loop'})]])),
   node:c=>{const g=c.createGain();return{in:g,out:g,set(){}}},
   draw:(g,w,h,f)=>{try{nbEtDraw(g,w,h,f)}catch(e){}},hnd:nbEtHnd});
  Object.defineProperty(FXDESC,'etape',{get:()=>'Tape and analogue echo: seven machines, four modes. '+(NBE.on?'Plays in 421Thalamus.':'Plays in 421Thalamus only (desktop app); the web engine lets the sound through.'),enumerable:true,configurable:true});
  try{const c=FXCAT.find(x=>x[0]==='Space & time');if(c&&!c[1].includes('etape'))c[1].splice(c[1].indexOf('tdelay')+1,0,'etape')}catch(e){}
  try{FXIC.etape='<circle cx="7.5" cy="11" r="4"/><circle cx="16.5" cy="11" r="4"/><path d="M3 19h18"/>'}catch(e){}
  try{DVDOCK.add('etape');DVSTART.etape={open:false}}catch(e){}
  try{if(typeof LTRA_FX!=='undefined'){}}catch(e){}
}}catch(e){console.warn('AudioLab Echo Tape',e)}
/* the Dock: the seven front controls stay in lane I's bottom dock; Machine, the mode switch and the note go top left; the rest into the tray (More) */
function nbEtOf(D){try{const t=curT();return t&&D&&D.dataset.d==='fx'?(t.fx||[]).find(q=>q.id===D.dataset.id):null}catch(e){return null}}
function nbEtArrange(D){const f=nbEtOf(D);if(!f||f.type!=='etape')return;const B=D.querySelector(':scope>.devb'),S0=B&&B.querySelector(':scope>.dfs');if(!B||!S0)return;
  D.classList.add('etdev');let top=B.querySelector(':scope>.ettop'),tray=B.querySelector(':scope>.ettray');
  if(!top){top=document.createElement('div');top.className='ettop';B.append(top)}
  if(!tray){tray=document.createElement('div');tray.className='ettray';tray.innerHTML='<div class="etg" data-g="tweak"></div><div class="etg etsel" data-g="sel"></div><div class="etg etfine" data-g="fine"></div>';B.append(tray)}
  tray.hidden=!NBET.open.has(f);const g=k=>tray.querySelector('[data-g='+k+']');
  /* the mode switch and the top selects */
  if(!top.querySelector('.etm'))top.insertAdjacentHTML('afterbegin','<span class="etm" role="group" aria-label="Mode">'+NBET.modes.map(([m,tip])=>`<button type="button" data-etm="${m}" title="${esc(m+': '+tip)}">${m}</button>`).join('')+'</span>');
  for(const b of top.querySelectorAll('[data-etm]')){const on=(f.p.mode||'One')===b.dataset.etm;b.classList.toggle('on',on);b.setAttribute('aria-pressed',on)}
  for(const s of S0.querySelectorAll('select[data-x],input[data-x],button[data-nact]')){const k=s.dataset.x,lab=s.closest('label')||s;
    if(k==='mach'||k==='sync'||k==='note'){if(k==='mach')for(const o of s.options){const m=NBET.mach.find(q=>q[0]===o.value);if(m)o.title=m[1]}top.append(lab)}else g('sel').append(lab)}
  const nr=top.querySelector('select[data-x=note]'),sy=String(f.p.sync||'note').toLowerCase();if(nr)(nr.closest('label')||nr).style.display=sy==='free'||f.p.mode==='Pattern'?'none':'';
  /* knobs and bars by key */
  const all=[...S0.querySelectorAll('[data-c]')].filter(el=>/^fx:/.test(el.dataset.c));
  /* every control is a knob, in the dock and in the tray (the frame had made some of them bars) */
  const D0=FXDEF.etape;all.forEach((el,i)=>{if(el.classList.contains('kn'))return;const k=el.dataset.c.split(':').pop(),d=D0.p[k];if(!d)return;const w=document.createElement('div');
    w.innerHTML=ctl('kn','fx:'+f.id+':'+k,D0.lab[k]||k,specD(d),()=>f.p[k]??d[2],v=>{f.p[k]=v;if(k==='time'){f.p.sync='free';const sl=B.querySelector('select[data-x=sync]');if(sl)sl.value='free'}changed(false)});
    const n=w.firstElementChild;if(n){el.replaceWith(n);all[i]=n}});
  for(const k of NBET.tweak.concat(NBET.fine)){const el=all.find(e=>e.dataset.c.split(':').pop()===k);if(el)g(NBET.tweak.includes(k)?'tweak':'fine').append(el)}
  /* the front: in the user's order, then More */
  const host=S0.querySelector('.pg-kn')||S0.querySelector('.fxk')||S0;
  for(const k of NBET.front){const el=all.find(e=>e.dataset.c.split(':').pop()===k);if(el)host.append(el)}
  let mb=S0.querySelector('.etmore');if(!mb){mb=document.createElement('button');mb.type='button';mb.className='etmore';S0.append(mb)}
  mb.textContent=tray.hidden?'More':'Less';mb.title=tray.hidden?'The tweak panel: Swing, Lean, Spread, Pulse, Smear, Fade, Tone, Duck, Glide, Age, Drive in, Level out, Cross feed and the fine settings':'Close the tweak panel';mb.setAttribute('aria-expanded',!tray.hidden);
  for(const x of S0.querySelectorAll('.fxs,.ndtb,.pg-hb,.pg-lv,.pg-env'))if(!x.querySelector('[data-c],select,input,button'))x.remove()}
try{const _dv4ET=dv4;dv4=function(D){let et=false;try{const f=nbEtOf(D);if(f&&f.type==='etape'){et=true;const B=D.querySelector(':scope>.devb');if(B)B.style.minWidth='';nbEtArrange(D)}}catch(e){console.warn('AudioLab Echo Tape panel',e)}
  const r=_dv4ET.apply(this,arguments);if(et)try{nbEtPill(D);if(typeof paintAll==='function')paintAll(D)}catch(e){}return r}
/* the preset pill sits right of the top row, never over it */
function nbEtPill(D){const B=D.querySelector(':scope>.devb'),pr=B&&B.querySelector(':scope>.dvdpre'),tp=B&&B.querySelector(':scope>.ettop');if(!pr||!tp)return;
  const L=(tp.offsetLeft+tp.offsetWidth+8)+'px';if(pr.style.left!==L||pr.style.top!=='4px'){pr.style.left=L;pr.style.top='4px';try{dvgDirty()}catch(e){}}}}catch(e){}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.etdev [data-etm],.etdev .etmore');if(!b)return;e.stopPropagation();const D=b.closest('.dev'),f=nbEtOf(D);if(!f)return;
  if(b.classList.contains('etmore')){if(NBET.open.has(f))NBET.open.delete(f);else NBET.open.add(f);D.classList.add('dvshow');try{renderFx()}catch(x){}return}
  if(f.p.mode===b.dataset.etm)return;try{pushUndo()}catch(x){}f.p.mode=b.dataset.etm;changed(true);try{renderFx()}catch(x){}},true);
{const st=document.createElement('style');st.textContent=`#fxin .etdev>.devb{position:relative}
#fxin .etdev>.devb>.ettop{position:absolute;left:8px;top:6px;z-index:3;display:flex;align-items:center;gap:6px;font-size:11px;color:#a3a7b4}
#fxin .etdev>.devb>.ettop label{display:flex;align-items:center;gap:4px;white-space:nowrap}#fxin .etdev>.devb>.ettop select{height:20px;font-size:11px;padding:0 4px;max-width:86px}
#fxin .etdev .etm{display:inline-flex;border-radius:6px;overflow:hidden;box-shadow:inset 0 0 0 1px rgba(255,255,255,.14)}
#fxin .etdev .etm button{height:20px;min-height:20px;padding:0 7px;font-size:11px;border:0;border-radius:0;background:transparent;color:#a3a7b4}
#fxin .etdev .etm button.on{background:color-mix(in srgb,#e8a255 30%,transparent);color:#fff}
#fxin .etdev>.devb>.ettray{position:absolute;left:8px;right:8px;top:32px;bottom:8px;z-index:4;overflow:auto;padding:8px 10px;border-radius:10px;background:rgba(16,14,12,.94);box-shadow:inset 0 0 0 1px rgba(255,255,255,.1);display:flex;flex-direction:column;gap:8px}
#fxin .etdev>.devb>.ettray[hidden]{display:none}
#fxin .etdev .ettray .etg{display:flex;flex-wrap:wrap;align-items:center;gap:6px 14px}#fxin .etdev .ettray .etg:empty{display:none}
#fxin .etdev .ettray .etg+.etg{padding-top:6px;box-shadow:inset 0 1px 0 rgba(255,255,255,.08)}
#fxin .etdev .ettray .etg>*{flex:none;margin:0!important}#fxin .etdev .ettray .hb{width:150px!important}
#fxin .etdev .ettray .etsel label{display:flex;align-items:center;gap:4px;font-size:11px;color:#a3a7b4;white-space:nowrap}#fxin .etdev .ettray select{height:20px;font-size:11px;padding:0 4px}
#fxin .etdev .etmore{height:22px;min-height:22px;padding:0 9px;font-size:11px;flex:none}`;document.head.append(st)}
/* task NB FX run 47: the analysis devices in 421Brain (alengine 0.43, core/dev_tap.h). Loudness, Spectrum, Tuner and Meter play
   in the engine (the sound passes untouched); the page sends each one's id (p._nbid) and the engine's meter lines carry, per
   device, the readings its 'al-meter' would post every 100 ms (Loudness, Meter) and the frames that passed (Spectrum, Tuner,
   Meter). While the engine sounds, the device's own analysers answer from those frames (as the master's do, page side of
   'meters from the engine') and its meter worklet's readings come from the engine (the web worklet's, of silence, are held
   back), so each display draws with its own code, unchanged. Reset (Loudness, Meter) also restarts the engine's readings.
   An engine before 0.43 leaves these devices out (the sound passes) and nothing changes here. */
const NBTP={d:new Map(),an:new WeakMap(),types:new Set(['loud','spec','tuner','measure'])};
{const _p=nbFxP;nbFxP=function(f){const p=_p.apply(this,arguments);return f&&f.id!=null&&NBTP.types.has(f.type)?Object.assign({},p,{_nbid:String(f.id)}):p}}
function nbTpLive(id){const D=NBTP.d.get(id);return!!(NBE.on&&D&&performance.now()-D.at<600)}
function nbTpX(id){try{if(typeof MFXM!=='undefined'&&MFXM.get(id))return MFXM.get(id);for(const N of NODES.values()){const x=N&&N.fxm&&N.fxm.get(id);if(x)return x}}catch(e){}return null}
function nbTpWire(X,id,k){if(!X||X._nbTp===id)return;X._nbTp=id;
  const A=(an,c)=>{if(an&&typeof an.getFloatTimeDomainData==='function')NBTP.an.set(an,{id,c})};
  if(k===2||k===3)A(X.an,-1);if(k===4){A(X.anM,-1);A(X.anW,-1);A(X.anS,-3);A(X.anL,0);A(X.anR,1)}
  const W=k===1?X:k===4?X.w:null;if(!W||W._nbTpW)return;W._nbTpW=1;W._nbK=k;
  const o=W.onmsg;W.onmsg=function(m){if(m&&m._nb)return o&&o.apply(this,arguments);if(nbTpLive(id)){if(k===1&&W._nbLast)Object.assign(W.m,W._nbLast);return}return o&&o.apply(this,arguments)};
  const oc=W.cmd;W.cmd=function(c){if(c==='reset'&&NBE.on){const Ap=nbApi();if(Ap&&Ap.cmd)Ap.cmd('tap',{id,reset:true}).catch(()=>{})}return oc.apply(this,arguments)}}
function nbTpIn(e){const now=performance.now();
  for(const id in e.tap){const v=e.tap[id];let D=NBTP.d.get(id);if(!D){D={L:new Float32Array(32768),R:new Float32Array(32768),w:0,at:0,tick:0};NBTP.d.set(id,D)}D.at=now;D.tick++;
    if(v.s){const b=atob(v.s),f=b.length>>2,L=D.L,R=D.R;let w=D.w;for(let i=0,o=0;i<f;i++,o+=4){let l=b.charCodeAt(o)|b.charCodeAt(o+1)<<8,r=b.charCodeAt(o+2)|b.charCodeAt(o+3)<<8;if(l&32768)l-=65536;if(r&32768)r-=65536;L[w&32767]=l/32767;R[w&32767]=r/32767;w++}D.w=w}
    const X=nbTpX(id);if(!X)continue;nbTpWire(X,id,+v.k);
    if(v.m&&v.m.length){const W=+v.k===1?X:+v.k===4?X.w:null;if(W)for(const m of v.m){m._nb=1;Object.assign(W.m,m);W._nbLast=m;try{if(W.onmsg)W.onmsg(m)}catch(er){}}}}}
function nbTpUse(an){const s=NBTP.an.get(an);if(!s||!nbTpLive(s.id))return null;return{D:NBTP.d.get(s.id),c:s.c}}
function nbTpTD(an,s,a){const n=Math.min(a.length,an.fftSize),D=s.D,w=D.w;for(let i=0;i<n;i++){const k=(w-n+i)&32767,l=D.L[k],r=D.R[k];a[i]=s.c===0?l:s.c===1?r:s.c===-3?(l-r)/2:(l+r)/2}return n}
function nbTpSpec(an,s){const n=an.fftSize,D=s.D;if(an._nbTt===D.tick&&an._nbTd&&an._nbTd.length===n/2)return an._nbTd;
  const re=new Float64Array(n),im=new Float64Array(n),x=new Float32Array(n);nbTpTD(an,s,x);for(let i=0;i<n;i++){const t=i/n;re[i]=x[i]*(.42-.5*Math.cos(2*Math.PI*t)+.08*Math.cos(4*Math.PI*t))}
  nbMFFT(re,im);const h=n/2,tau=an.smoothingTimeConstant;let sm=an._nbTs;if(!sm||sm.length!==h)sm=an._nbTs=new Float32Array(h);const d=an._nbTd&&an._nbTd.length===h?an._nbTd:(an._nbTd=new Float32Array(h));
  for(let k=0;k<h;k++){const m=Math.hypot(re[k],im[k])/n;sm[k]=tau*sm[k]+(1-tau)*m;d[k]=sm[k]>0?20*Math.log10(sm[k]):-Infinity}an._nbTt=D.tick;return d}
try{const P=AnalyserNode.prototype,oF=P.getFloatTimeDomainData,oB=P.getByteTimeDomainData,oFF=P.getFloatFrequencyData,oBF=P.getByteFrequencyData;
  P.getFloatTimeDomainData=function(a){const s=nbTpUse(this);if(!s)return oF.call(this,a);nbTpTD(this,s,a)};
  P.getByteTimeDomainData=function(a){const s=nbTpUse(this);if(!s)return oB.call(this,a);const t=new Float32Array(Math.min(a.length,this.fftSize));nbTpTD(this,s,t);for(let i=0;i<t.length;i++)a[i]=Math.max(0,Math.min(255,Math.floor(128*(1+t[i]))))};
  P.getFloatFrequencyData=function(a){const s=nbTpUse(this);if(!s)return oFF.call(this,a);const d=nbTpSpec(this,s),n=Math.min(a.length,d.length);for(let i=0;i<n;i++)a[i]=d[i]};
  P.getByteFrequencyData=function(a){const s=nbTpUse(this);if(!s)return oBF.call(this,a);const d=nbTpSpec(this,s),n=Math.min(a.length,d.length),lo=this.minDecibels,k=255/(this.maxDecibels-lo);for(let i=0;i<n;i++)a[i]=Math.max(0,Math.min(255,Math.floor((d[i]-lo)*k)))}}catch(e){console.warn('421Thalamus analysis devices',e)}
try{const A=nbApi();if(A&&A.on)A.on(e=>{if(e&&e.ev==='meters'&&e.tap)try{nbTpIn(e)}catch(er){console.warn('421Thalamus analysis devices',er)}})}catch(e){}
/* end task NB FX run 47 */
/* ===== task NB N1 part 1 (the user, 3 Dec 22:51: "when you have a VST open and you press the window of the VST, the QWERTY keyboard
   doesn't respond anymore to play"): a key pressed while a plug-in's window has the keyboard comes from 421Brain as {ev:'key'} and is
   played as if typed into the page: the QWERTY piano, the transport and the shortcuts keep working while the plug-in is clicked. Keys
   the plug-in needs for its own text fields stay its own (421Brain sends none of them); Command-W closes the plug-in window. */
function nbKeyIn(e){if(!e||!e.code)return;const m=+e.mods||0,t=document.body;if(!t)return;
  const o={key:e.key||'',code:e.code,shiftKey:!!(m&1),ctrlKey:!!(m&2),altKey:!!(m&4),metaKey:!!(m&8),repeat:!!e.rep,modifierCapsLock:!!(m&16),bubbles:true,cancelable:true,composed:true};
  try{t.dispatchEvent(new KeyboardEvent(e.down?'keydown':'keyup',o))}catch(x){console.warn('421Thalamus plug-in key',x)}}
try{const A=nbApi();if(A&&A.on)A.on(e=>{if(e&&e.ev==='key')nbKeyIn(e)})}catch(e){}
/* end task NB N1 part 1 */
/* ===== task NB N0 (the user, 3 Dec 23:26: "It plays through my main speakers when the Zoom is selected"): 421Brain plays on
   exactly the chosen output. Task AK's block (after this one) matches the choice to 421Brain's list and reopens on every
   change; this block makes every such open "strict" (alengine 0.50: that device or nowhere, never the default in its place;
   a chosen device that is not found is sent by name, so the engine refuses it in one sentence and AK's line offers the
   device before), follows the Mac's default when System default is the choice, opens the chosen device again when it comes
   back, waits for the end of a recording or an export, sets the two buffers again on a new device, and shows under the
   output choice where 421Brain really plays (UID in the tooltip). ===== */
const NBO={wired:false,uid:''};
/* a match by shared words alone (“Studio Display Speakers” to “MacBook Pro Speakers”) is not the chosen device: only the same name, or one name inside the other */
function nbOutSure(name,match){const n=akNorm(name),m=akNorm(match);return!!(n&&m&&(n===m||n.includes(m)||m.includes(n)))}
function nbN0Wire(){if(NBO.wired)return;try{if(typeof akNbDev!=='function'||typeof akNbOut!=='function'||typeof AK!=='object')return}catch(e){return}NBO.wired=true;
  const dev=akNbDev;akNbDev=async function(A){const r=await dev.apply(this,arguments);const L=(typeof AK==='object'&&AK.last)||{};
    if(r&&r.uid&&nbOutSure(L.name,L.match))return Object.assign({},r,{strict:true,name:L.match||L.name||''});
    if(L.sink)return{strict:true,uid:'missing:'+(L.name||L.sink),name:L.name||'the chosen output'};   /* chosen but not in the list: refused, never the default */
    return{strict:true}};
  const out=akNbOut;akNbOut=function(){try{if(NBR.on||NBX.busy)return}catch(e){}return out.apply(this,arguments)}}
setTimeout(nbN0Wire,0);setInterval(nbN0Wire,2000);
setInterval(()=>{const A=nbApi();if(!A||!A.on||NBO.off)return;NBO.off=A.on(e=>{if(!e||!NBE.on||!NBE.ready||typeof akNbOut!=='function')return;
  if(e.ev==='default-output'&&!(UI.sink||''))akNbOut();   /* System default is the choice: the Mac's new default */
  else if(e.ev==='devices'&&typeof AK==='object'&&AK.failSink!==null&&AK.failSink===(UI.sink||'')){AK.failSink=null;setTimeout(akNbOut,300)}})},1000);   /* the chosen device is back */
setInterval(()=>{try{const st=NBE.on&&NBE.st;if(st&&st.uid&&st.uid!==NBO.uid){if(NBO.uid&&typeof NBT==='object'){NBT.dev0=0;NBT.sig=''}NBO.uid=st.uid}   /* AK's (c): the two buffers again on a new device */
  const sel=document.getElementById('outSel');let el=document.getElementById('nbOutLine');
  if(!sel||!NBE.on||!st){if(el)el.remove();return}
  if(!el){el=document.createElement('small');el.id='nbOutLine';el.style.cssText='display:block;opacity:.75;margin-top:4px';sel.insertAdjacentElement('afterend',el)}
  const t=st.open?'421Thalamus plays through '+(st.device||'?')+(st.rate?' at '+st.rate+' Hz':'')+(st.onChosen===false?' (not the chosen output)':'')+'.':'421Thalamus plays nowhere: the chosen output is not open.';
  if(el.textContent!==t)el.textContent=t;el.title=st.uid?'Device UID: '+st.uid:''}catch(e){}},1000);
/* end task NB N0 */
/* ===== task NB N1 parts 2 and 3 (the user, 3 Dec 22:55: plug-in windows "Inside the app, mixer style": "the window is windowless,
   but there is just like an X to close it on the right, and there is a tab to grab it"): 421Brain (alengine 0.52) keeps the plug-in
   in a borderless panel that never takes the app's keyboard; this block draws its frame in the mixer's floating-window look (a tab
   above the right edge with the grip and an X, a thin edge around the plug-in) and sends the hole's place in page px; the shell
   turns it into screen points, and follows the app window's moves, full screen and the app going to the background.
   task VF (the user, 4 Dec 15:17: "a big black empty space", "the window moves much more to the right than your mouse does",
   "make sure you cannot drag it outside the screen"): ONE unit everywhere, page px (the viewport's CSS px, as clientX,
   getBoundingClientRect and innerWidth give them). The UI zoom is CSS zoom on <html>, so a style px is page px / ZOOM: the frame
   is drawn from page px once (nbVfPut), the hole is sent in page px (the shell: x the window's zoom factor + its content origin =
   screen points; the engine's points / that factor = cssW, page px). The frame is the plug-in's exact size and follows its own
   resizes (and the corner grip when the plug-in allows resizing, alengine 0.59 'size'); a drag moves it 1:1 with the pointer; the
   tab (grip, name, X) always stays inside the window (clamped while dragging, after the window shrinks or the UI zoom changes);
   a double-click on the tab or the command "Bring plug-in windows back" puts it in the middle. ===== */
const NBF={m:new Map(),z:2147466000,n:0,zoom:0};
(function(){if(document.getElementById('nbPfCss'))return;const st=document.createElement('style');st.id='nbPfCss';
  st.textContent='.nbpf{position:fixed;box-sizing:content-box;border:1px solid rgba(255,255,255,.24);border-radius:0 0 6px 6px;background:#000;pointer-events:none;transition:none!important;animation:none!important}.nbpf *{transition:none!important}'+
  '.nbpfh{position:absolute;top:-31px;right:-1px;height:30px;display:flex;align-items:center;gap:6px;padding:0 3px 0 12px;box-sizing:border-box;border-radius:10px 10px 0 0;background:rgb(var(--gtr2,30,33,42));border:1px solid rgba(255,255,255,.24);border-bottom:0;cursor:grab;pointer-events:auto;user-select:none;max-width:100%}'+
  '.nbpfh::before{content:"";flex:none;width:22px;height:14px;border-radius:4px;background:radial-gradient(circle,rgba(255,255,255,.35) 1.1px,transparent 1.3px) 0 0/6px 5px;opacity:.7}'+
  '.nbpfh span{font:var(--fw6,600) var(--fs1,11px) var(--ffu,system-ui);opacity:.7;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:220px}'+
  '.nbpfh.drag{cursor:grabbing}.nbpfx{flex:none;width:24px;height:24px;min-height:24px!important;padding:0!important;display:grid;place-items:center;border-radius:7px;background:transparent!important;border:0!important;cursor:pointer;opacity:.75}.nbpfx:hover{opacity:1;background:rgba(255,255,255,.1)!important}'+
  '.nbpfg{position:absolute;right:-15px;bottom:-15px;width:14px;height:14px;display:none;cursor:nwse-resize;pointer-events:auto;background:linear-gradient(135deg,transparent 45%,rgba(255,255,255,.45) 45% 55%,transparent 55% 70%,rgba(255,255,255,.45) 70% 80%,transparent 80%)}.nbpf.rz .nbpfg{display:block}';
  document.head.appendChild(st)})();
function nbVfZ(){try{return typeof ZOOM==='number'&&ZOOM>0?ZOOM:1}catch(e){return 1}}
/* draws the frame from its page px: the hole (the plug-in) at f.x, f.y, f.w x f.h; the 1px edge around it */
function nbVfPut(f){const Z=nbVfZ(),s=f.el.style;s.left=(f.x/Z-1)+'px';s.top=(f.y/Z-1)+'px';s.width=(f.w/Z)+'px';s.height=(f.h/Z)+'px'}
/* the tab's edges from the hole's top-left, page px (measured, so it follows the UI zoom and the tab's own width) */
function nbVfTab(f){const Z=nbVfZ(),t=f.el.querySelector('.nbpfh').getBoundingClientRect(),r=f.el.getBoundingClientRect(),hx=r.left+Z,hy=r.top+Z;
  return{l:t.left-hx,r:t.right-hx,t:t.top-hy,b:t.bottom-hy}}
/* the tab (grip, name, X) stays inside the window: part of the plug-in may pass an edge, never the tab */
function nbVfClamp(f){const d=nbVfTab(f),W=innerWidth,H=innerHeight,c=(lo,hi,v)=>lo>hi?lo:Math.min(hi,Math.max(lo,v));
  f.x=c(-d.l,W-d.r,f.x);f.y=c(-d.t,H-d.b,f.y)}
function nbVfPlace(f){nbVfPut(f);nbVfClamp(f);nbVfPut(f)}
function nbVfCentre(f,o){const d=nbVfTab(f);f.x=(innerWidth-f.w)/2+(o||0);f.y=(innerHeight-f.h+d.t)/2+(o||0);nbVfPlace(f);nbPfSend(f)}
function nbVfBack(){let i=0;for(const f of NBF.m.values())nbVfCentre(f,24*(i++%8));if(!i)toast('No plug-in window is open.')}
window.nbVfBack=nbVfBack;
try{if(nbApi()&&typeof SCA!=='undefined'&&typeof SCM!=='undefined'&&!SCM.has('nb.vfback')){SCA.push({id:'nb.vfback',g:'help',l:'Bring plug-in windows back',d:'puts every open VST3 plug-in window in the middle of the app window',ic:'M4 4h16v16H4zM9 12h6M12 9v6',run:()=>nbVfBack()});SCM.set('nb.vfback',SCA[SCA.length-1])}}catch(e){}
/* the hole: the plug-in's place in page px */
function nbPfHole(f){return{x:f.x,y:f.y,w:f.w,h:f.h,show:!document.hidden}}
function nbPfSend(f){if(f.q)return;f.q=requestAnimationFrame(async()=>{f.q=0;const A=nbApi();if(!A||!NBF.m.has(f.key))return;
  const o=Object.assign({key:f.key,action:'frame',page:true},nbPfHole(f));const r=await A.cmd('editor',o).catch(()=>null);
  if(r&&!r.ok&&/not open|action is/.test(r.error||''))nbPfDrop(f.key,false);   /* closed meanwhile, or an engine without panels */
  else if(r&&r.ok){if('resizable'in r)f.el.classList.toggle('rz',!!r.resizable);if(r.cssW)nbPfSize(f,r.cssW,r.cssH)}})}
/* the plug-in's size in page px (the shell's cssW): the frame takes exactly that size, its top-left stays */
function nbPfSize(f,w,h){w=Math.max(1,+w||0);h=Math.max(1,+h||0);if(Math.abs(w-f.w)<.5&&Math.abs(h-f.h)<.5)return;f.w=w;f.h=h;nbVfPlace(f);nbPfSend(f)}
function nbPfDrop(key,tell){const f=NBF.m.get(key);if(!f)return;NBF.m.delete(key);if(f.q)cancelAnimationFrame(f.q);if(f.gq)cancelAnimationFrame(f.gq);f.el.remove();
  const A=nbApi();if(tell&&A)A.cmd('editor',{key,action:'close'}).catch(()=>{})}
function nbPfShow(sp,r){let f=NBF.m.get(sp.key);
  if(!f){const el=document.createElement('div');el.className='nbpf';el.dataset.key=sp.key;
    el.innerHTML='<div class="nbpfh" title="Drag to move, double-click to bring it to the middle"><span></span><button class="nbpfx" title="Close (⌘W)"><svg width="12" height="12" viewBox="0 0 12 12"><path d="M2 2l8 8M10 2l-8 8" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"/></svg></button></div><div class="nbpfg" title="Drag to resize"></div>';
    el.querySelector('span').textContent=sp.name||'Plug-in';
    const w=+r.cssW||+r.width||600,h=+r.cssH||+r.height||400;el.style.zIndex=++NBF.z;
    document.body.appendChild(el);f={key:sp.key,el,w,h,x:0,y:0,q:0,gq:0};NBF.m.set(sp.key,f);
    if(r.resizable)el.classList.add('rz');
    nbVfPut(f);{const d=nbVfTab(f),o=24*(NBF.n++%8);f.x=(innerWidth-w)/2+o;f.y=(innerHeight-h+d.t)/2+o}nbVfPlace(f);
    const tab=el.querySelector('.nbpfh'),grip=el.querySelector('.nbpfg');
    el.querySelector('.nbpfx').onclick=e=>{e.stopPropagation();nbPfDrop(sp.key,true)};
    tab.onpointerdown=e=>{if(e.button!==0||e.target.closest('.nbpfx'))return;e.preventDefault();el.style.zIndex=++NBF.z;tab.classList.add('drag');
      const gx=e.clientX-f.x,gy=e.clientY-f.y;try{tab.setPointerCapture(e.pointerId)}catch(x){}   /* page px both: the tab stays under the pointer at any zoom */
      tab.onpointermove=m=>{f.x=m.clientX-gx;f.y=m.clientY-gy;nbVfPlace(f);nbPfSend(f)};
      tab.onpointerup=tab.onpointercancel=()=>{tab.onpointermove=null;tab.classList.remove('drag');nbPfSend(f)}};
    tab.ondblclick=e=>{if(e.target.closest('.nbpfx'))return;nbVfCentre(f,0)};
    grip.onpointerdown=e=>{if(e.button!==0)return;e.preventDefault();e.stopPropagation();el.style.zIndex=++NBF.z;
      const x0=e.clientX,y0=e.clientY,w0=f.w,h0=f.h;let want=null;try{grip.setPointerCapture(e.pointerId)}catch(x){}
      grip.onpointermove=m=>{want={w:Math.max(80,w0+m.clientX-x0),h:Math.max(60,h0+m.clientY-y0)};if(f.gq)return;
        f.gq=requestAnimationFrame(async()=>{f.gq=0;const A=nbApi(),o=want;if(!A||!o||!NBF.m.has(f.key))return;
          const r=await A.cmd('editor',{key:f.key,action:'size',page:true,w:o.w,h:o.h}).catch(()=>null);   /* the plug-in may answer another size (its own steps) */
          if(r&&r.ok&&r.cssW)nbPfSize(f,r.cssW,r.cssH);else if(r&&!r.ok)el.classList.remove('rz')})};
      grip.onpointerup=grip.onpointercancel=()=>{grip.onpointermove=null}}}
  else f.el.style.zIndex=++NBF.z;
  if(r.cssW)nbPfSize(f,r.cssW,r.cssH);nbPfSend(f)}
window.nbPfShow=nbPfShow;
try{const A=nbApi();if(A&&A.on)A.on(e=>{if(!e||e.ev!=='editor'||!e.key)return;const f=NBF.m.get(e.key);if(!f)return;
  if(e.open===false)nbPfDrop(e.key,false);else if(e.inApp&&e.cssW)nbPfSize(f,e.cssW,e.cssH)})}catch(e){}
addEventListener('resize',()=>{for(const f of NBF.m.values()){nbVfPlace(f);nbPfSend(f)}});   /* a smaller window, another screen: a frame outside comes back in */
document.addEventListener('visibilitychange',()=>{for(const f of NBF.m.values())nbPfSend(f)});
setInterval(()=>{if(NBF.m.size&&(!NBE.on||!NBE.ready))for(const k of[...NBF.m.keys()])nbPfDrop(k,false);   /* 421Brain stopped: its panels went with it */
  const Z=nbVfZ();if(NBF.zoom!==Z){NBF.zoom=Z;for(const f of NBF.m.values()){nbVfPlace(f);nbPfSend(f)}}},1000);   /* the UI zoom changed: same page px, the tab back inside */
/* end task NB N1 parts 2 and 3 */
/* ===== task NB launch (alengine 0.56, FT-F8b's 'NB needs'): the clip launcher switches on the frame in 421Brain. Before, every
   launch and switch sent the whole song again (a reload: the switch could land late). Now, when only the launched tracks' clips
   changed since the last send, each of those tracks gets its new clips with the engine's 'clips' command (the scene's own clip
   format, the same nbScene, also through task NP 7's tempo line); the engine swaps them in just before the track's next quantum,
   and as the page sends a launch well before its point, where the old and the new clips agree, the switch is on the frame. A
   refusal (an older engine or shell, slides or pressure, a new sound, anything else changed) sends the song as before. Nothing
   else changes: clip edits and every other track still go the old way. Names nbL..., NBL. ===== */
const NBL={on:true,n:0,fall:0,why:''};
function nbLTry(){if(!NBL.on||typeof FTL8B==='undefined'||!FTL8B.st||!FTL8B.st.size||!NBE.sent||NBX.busy)return null;const A=nbApi();if(!A||!NBE.ready)return null;
  let sc,old;try{sc=nbScene();old=JSON.parse(NBE.sent)}catch(e){return null}
  if(sc.bufs.length||!old||!Array.isArray(old.nodes)||old.nodes.length!==sc.scene.nodes.length)return null;
  const J=JSON.stringify,bare=x=>J(Object.assign({},x,{nodes:x.nodes.map(n=>{const o=Object.assign({},n);delete o.clips;delete o.aclips;return o})}));
  if(bare(old)!==bare(sc.scene))return null;
  const ch=[];sc.scene.nodes.forEach((n,i)=>{const o=old.nodes[i];if(J(n.clips)!==J(o.clips)||J(n.aclips)!==J(o.aclips))ch.push(n)});
  if(!ch.length||ch.some(n=>!FTL8B.st.has(String(n.id))))return null;
  const js=J(sc.scene),sk=nbSkel(sc.scene),tm=typeof npTmOn==='function'&&npTmOn();NBE.sent=js;NBP.sk=sk;
  return(async()=>{for(const n of ch){let node={};if(n.clips)node.clips=n.clips;if(n.aclips)node.aclips=n.aclips;
      const z=FTL8B.st.get(String(n.id)),nx=z&&z.nx;let at=nx&&nx.pass===play.pass?+nx.q:null;
      if(tm){try{node=npTmScene({nodes:[node]}).nodes[0];if(at!=null)at=npTmW(at)}catch(e){}}
      const o={n:String(n.id),node:J(node)};if(at!=null&&isFinite(at))o.at=at;
      let r;try{r=await A.cmd('clips',o)}catch(e){r={ok:false,error:String(e&&e.message||e)}}
      if(!r||!r.ok){NBL.fall++;NBL.why=(r&&r.error)||'no answer';if(/unknown command/.test(NBL.why))NBL.on=false;if(NBE.sent===js)NBE.sent='';return nbLFull(true)}}
    NBL.n++})()}
let nbLFull=null;
{const _s=nbSend;nbLFull=_s;nbSend=function(force){if(!force){const p=nbLTry();if(p)return p}return _s.apply(this,arguments)}}
/* end task NB launch */
/* ===== end of task NB's block ===== */
