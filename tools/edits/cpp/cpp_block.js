/* ===== task CPP (Ilja, 20 Dec 2026: "translate it to C++ and implement it seamlessly"): the page's heavy maths moves into 421Thalamus,
   stage by stage, each one a port to the bit of the page's own function (tools/native-lab/ajob_same_check.js), each with the page's
   JavaScript kept as the fallback (web preview, an older engine, any error) and its own off switch.
   Stage 1: the waveform analysis. peaks(buf) (2000 bins at load, decode and warp renders) and dsBandJob (bands + loudness body, which
   ran on the main thread in 6 ms slices) run as 'ajob' jobs on the engine's low-priority job threads (alengine 1.65). The audio goes to
   the engine once per buffer (the same file the project send uses, so the project never sends it again).
   peaks() still answers at once: with an empty picture of the right shape that is filled in place when the engine answers (a few ms; a
   save in between fills it with the page's own function first, so a file never holds an empty picture).
   Off: UI.cppX=false (every stage), UI.cppWave=false (this stage). Short audio (under CPP.minFrames) stays on the page: sending it costs
   more than computing it. cppStat(): counters. ===== */
const CPP={minFrames:262144,q:new Map(),pend:new WeakSet(),no:false,nk:new Set(),st:{jobs:0,ms:0,engMs:0,fall:0,sent:0,sentMB:0,err:''}};
function cppApi(){const A=typeof nbApi==='function'?nbApi():null;return A&&typeof A.job==='function'?A:null}
function cppOn(stage,kind){return UI.cppX!==false&&UI['cpp'+stage]!==false&&!CPP.no&&!(kind&&CPP.nk.has(kind))&&typeof NBE==='object'&&NBE.on&&!!cppApi()}
function cppStat(){return Object.assign({on:cppOn('Wave'),pendingKeys:CPP.q.size},CPP.st)}
/* one engine job for a buffer; jobs for the same buffer queue behind each other, so its audio is sent only once */
function cppJob(kind,buf,o){const key=nbKey(buf),prev=CPP.q.get(key)||Promise.resolve();
  const p=prev.catch(()=>{}).then(async()=>{const A=cppApi();if(!A)throw new Error('no engine');const t0=performance.now();
    const ch=()=>{const a=[];for(let i=0;i<Math.min(2,buf.numberOfChannels);i++)a.push(buf.getChannelData(i));return a};
    const known=NBE.sentKeys&&NBE.sentKeys.has(key);let r=await A.job(kind,known?{key,sr:buf.sampleRate}:{key,sr:buf.sampleRate,ch:ch()},o);
    if(r&&!r.ok&&r.need){r=await A.job(kind,{key,sr:buf.sampleRate,ch:ch()},o)}
    if(!r||!r.ok)throw cppErr(kind,r)
    if(!known){NBE.sentKeys.add(key);CPP.st.sent++;CPP.st.sentMB+=buf.length*Math.min(2,buf.numberOfChannels)*4/1048576}
    CPP.st.jobs++;CPP.st.ms+=performance.now()-t0;CPP.st.engMs+=+r.ms||0;return r});
  CPP.q.set(key,p);p.then(()=>{if(CPP.q.get(key)===p)CPP.q.delete(key)},()=>{if(CPP.q.get(key)===p)CPP.q.delete(key)});return p}
/* an engine or shell that does not know a kind (older build): that kind stays on the page; no 'ajob' at all: every kind */
function cppErr(kind,r){const er=String(r&&r.error||'no answer');CPP.st.err=er;if(/unknown command/.test(er))CPP.no=true;else if(/unknown job|unknown kind/.test(er))CPP.nk.add(kind);return new Error(er)}
/* a job on audio that is no project buffer (a sample being listened to, a loudness map piece): written to a temporary file */
async function cppTmp(kind,ch,sr,o){const A=cppApi();if(!A)throw new Error('no engine');const t0=performance.now();const r=await A.job(kind,{tmp:1,sr,ch},o);
  if(!r||!r.ok)throw cppErr(kind,r);CPP.st.jobs++;CPP.st.ms+=performance.now()-t0;CPP.st.engMs+=+r.ms||0;return r}
function cppRedraw(){try{CLC.clear()}catch(_){}dirty=true}
/* peaks: the page's function as it is, kept for the fallback and for a save that comes before the engine's answer */
{const _pk=peaks;
 const fillJS=P=>{if(!CPP.pend.has(P))return;CPP.pend.delete(P);const Q=_pk(P._cppBuf);P.set(Q);if(P.ch&&Q.ch)P.ch.forEach((c,k)=>c.set(Q.ch[k]));delete P._cppBuf;CPP.st.fall++;cppRedraw()};
 CPP.fillNow=fillJS;
 peaks=function(buf){if(!buf||!cppOn('Wave')||!(buf.length>=CPP.minFrames)||!(buf.numberOfChannels>0))return _pk.apply(this,arguments);
  const N=2000,nc=Math.min(2,buf.numberOfChannels),P=new Float32Array(N*2);P.ch=[];for(let c=0;c<nc;c++)P.ch.push(new Float32Array(N*2));
  Object.defineProperty(P,'_cppBuf',{value:buf,configurable:true,enumerable:false});CPP.pend.add(P);
  cppJob('wave',buf,{peaks:true,bands:false,pn:N}).then(r=>{if(!CPP.pend.has(P))return;const x=r.parts;if(!x.P||x.P.length!==P.length)throw new Error('peaks size');
    P.set(x.P);P.ch.forEach((c,k)=>{if(x['C'+k])c.set(x['C'+k])});CPP.pend.delete(P);delete P._cppBuf;cppRedraw()}).catch(()=>fillJS(P));
  return P}}
/* a picture that is still being made is never saved empty */
{const _enc=pfPeaksEnc;pfPeaksEnc=function(P){if(P&&CPP.pend.has(P))CPP.fillNow(P);return _enc.apply(this,arguments)}}
/* bands and loudness body: the same fields as dsBandJob leaves on e, from the engine; the page's slices only as the fallback */
{const _bj=dsBandJob;
 dsBandJob=function(buf,N,e){if(!buf||!cppOn('Wave')||!(buf.length>=CPP.minFrames)||!(buf.numberOfChannels>0))return _bj.apply(this,arguments);
  e.n=0;cppJob('wave',buf,{peaks:false,bands:true,n:N,fc0:DSW_FC[0],fc1:DSW_FC[1]}).then(r=>{const x=r.parts,nc=Math.min(2,buf.numberOfChannels),ch=[],rch=[];
    for(let k=0;k<nc;k++){if(!x['B'+k]||x['B'+k].length!==N*3||!x['R'+k])throw new Error('bands size');ch.push(x['B'+k]);rch.push(x['R'+k])}
    e.ch=ch;e.rch=rch;e.mono=nc===1?ch[0]:x.BM;e.rmono=nc===1?rch[0]:x.RM;e.eng=1;e.ms=performance.now()-e.t0;e.ok=true;cppRedraw()}).catch(()=>{CPP.st.fall++;_bj(buf,N,e)})}}
/* ---- stage 2 (alengine 1.66): hits, the sample browser's listening, the loudness map's cells. Off: UI.cppHits / UI.cppListen / UI.cppMap=false ---- */
/* hits: wrpOnsets + wrpDrum of a clip's source, as the warp worker's 'ons' job answered them (the buffer's audio is usually there already) */
{const _wo=wrpOns;
 wrpOns=function(c){const o=WRPON.get(c.buf);if(o==='p')return null;if(o&&WRPDR.has(c.buf))return o;const B=BUFS.get(c.buf);
  if(!B||!cppOn('Hits','hits')||!(B.buf.numberOfChannels>0))return _wo.apply(this,arguments);
  WRPON.set(c.buf,'p');cppJob('hits',B.buf,{}).then(r=>{const x=r.res;if(!x||!Array.isArray(x.ons))throw new Error('hits');warpDone({data:{t:'ons',buf:c.buf,ons:x.ons,dr:Number(x.dr)}})})
   .catch(()=>{CPP.st.fall++;if(WRPON.get(c.buf)==='p')WRPON.delete(c.buf);_wo(c)});return null}}
/* the sample browser: key, pitch colour and sound words of a file from the engine (its first 30 s go there); tempo and the rest stay here */
{const _af=sbxAnalyseFile;
 sbxAnalyseFile=async function(e,f){if(!f||f.size>24e6||!cppOn('Listen','listen'))return _af.apply(this,arguments);let buf;
  try{const oc=FTA.oc||(FTA.oc=new OfflineAudioContext(1,1,44100));buf=await oc.decodeAudioData(await f.arrayBuffer())}catch(x){return{v:SBX_V,d:0,b:0,k:null,t:'?'}}
  if(!sbxIdle())return null;let x=null;
  try{const sr=buf.sampleRate,cut=Math.min(buf.length,sr*30),ch=[];for(let i=0;i<Math.min(2,buf.numberOfChannels);i++)ch.push(buf.getChannelData(i).slice(0,cut));x=(await cppTmp('listen',ch,sr,{len:buf.length})).res}catch(_){CPP.st.fall++}
  await ftsbTick();let t=null;try{t=ftsbTempo(buf,e.n)}catch(_){}await ftsbTick();if(!sbxIdle())return null;
  if(!x)return sbxAnalyseBuffer(buf,e.n,{t});
  const N=v=>typeof v==='string'?Number(v):v,F=x.feat?{br:N(x.feat.br),pu:N(x.feat.pu),nz:N(x.feat.nz),lo:N(x.feat.lo),tn:N(x.feat.tn),ai:N(x.feat.ai),fp:x.feat.fp.map(N)}:null;
  return sbxAnalyseBuffer(buf,e.n,{k:x.key||null,t,F,ch:x.chroma?x.chroma.map(N):null})}}
/* the loudness map: the cells of one rendered piece (mapAnalyze asks; null = it measures them itself) */
async function cppMapCells(buf,sr,off,spq,n,k1,k2){if(!cppOn('Map','map')||!buf||!(buf.numberOfChannels>0)||!(n>0))return null;
  try{const[A,B]=kBiquads(sr),o={off,spq,n,k1,k2};A.forEach((v,i)=>{o['a'+i]=v});B.forEach((v,i)=>{o['b'+i]=v});
    const ch=[buf.getChannelData(0)];if(buf.numberOfChannels>1)ch.push(buf.getChannelData(1));const P=(await cppTmp('map',ch,sr,o)).parts;
    for(const k of['mn','mx','lo','md','hi','ms','pk','cn'])if(!P[k]||P[k].length!==n)throw new Error('map size');return P}catch(_){CPP.st.fall++;return null}}
/* ---- stage 3a (alengine 1.67): the warp worker's Smooth, Tones, Texture, Beats and Re-Pitch renders. Off: UI.cppWarp=false.
   stage 3b (alengine 1.68): Complex Light / Normal / High with Signalsmith built into the engine (the same by ear as the worker's
   WebAssembly core, not to the bit). Off: UI.cppCx=false.
   A render message for the worker goes to the engine instead; its answer comes back through warpDone as the worker's would. More
   than two channels or any engine error: the worker, as before. ---- */
function cppWarpOk(d){return !!(d&&!d.t&&d.chs&&d.chs.length>0&&d.chs.length<=2&&d.pts&&d.pts.length>=2&&(d.mode==='cx'?cppOn('Cx','cx'):cppOn('Warp','warp')))}
function cppWarp(d,post){const o=d.o||{},cx=d.mode==='cx',m=cx?{q:d.q==='l'?1:d.q==='h'?2:0,guard:true}:{mode:d.mode==='beats'||d.mode==='pitch'?d.mode:''};m.pts=d.pts.map(p=>p.s+','+p.t).join(',');
  if(Array.isArray(o.ons))m.ons=o.ons.join(',');for(const k of['g','gs','f','be'])if(o[k]!=null)m[k]=+o[k];if(o.ton)m.ton=true;if(o.tex)m.tex=true;if(o.bl)m.bl=String(o.bl);
  cppTmp(cx?'cx':'warp',d.chs,d.sr,m).then(r=>{const out=[];for(let k=0;k<d.chs.length;k++){const a=r.parts['O'+k];if(!a)throw new Error('warp parts');out.push(a)}
    const x=r.res,ons=x&&Array.isArray(x.ons)?x.ons:null;warpDone({data:{id:d.id,key:d.key,cid:d.cid,buf:d.buf,ons,out,beats:d.beats,sr:d.sr,ms:+r.ms||0,mode:d.mode,q:d.q,err:''}})})
   .catch(()=>{CPP.st.fall++;post(d,d.chs.map(a=>a.buffer))})}
{const _ww=warpWorker;warpWorker=function(){const w=_ww.apply(this,arguments);if(w&&!w._cpp){w._cpp=1;const pm=w.postMessage.bind(w);w.postMessage=function(d,tr){if(cppWarpOk(d)){cppWarp(d,pm);return}return pm(d,tr)}}return w}}
/* ---- stage 4 (alengine 1.69): Audio to MIDI's analysis (a2dCore), the Pitch Editor's analysis and render (cpeCall 'an' / 'r'), and
   the clip devices' Transpose (cdvCall 'pitch' with the stretcher: kind cx, the same by ear). Off: UI.cppA2m, UI.cppCpe, UI.cppCdv=false. ---- */
async function cppA2m(x,sr,all){const r=await cppTmp('a2m',[x],sr,{sr,all:!!all}),P=r.parts,R=r.res||{};if(!P.f0||R.F!==P.f0.length)throw new Error('a2m parts');
  const o={F:R.F,H:R.H,W:R.W,f0:P.f0,ap:P.ap,rms:P.rms,flux:P.flux};if(all)Object.assign(o,{x:null,sr,sal:P.sal,NB:R.NB,band:P.band,flat:P.flat,env:P.env,EH:R.EH,dur:x.length/sr});return o}
{const _a=a2dCore;a2dCore=function(x,sr){if(!cppOn('A2m','a2m')||!x||!x.length)return _a.apply(this,arguments);const xc=x.slice();return cppA2m(x,sr,true).catch(()=>{CPP.st.fall++;return _a(xc,sr)})}}
{const _c=cpeCall;cpeCall=function(op,o,tr){if(!cppOn('Cpe','cpe')||!o)return _c.apply(this,arguments);
  if(op==='an'&&o.x){const xc=o.x.slice();return cppA2m(o.x,o.sr,false).catch(()=>{CPP.st.fall++;return _c(op,Object.assign({},o,{x:xc}),[xc.buffer])})}
  if(op==='r'&&o.chs&&o.chs.length&&o.chs.length<=2){const nt=[];for(const n of o.n||[]){nt.push(n.a,n.b,n.p,n.d,n.dr,n.vb,n.fm,n.g,n.pl?n.pl.length:-1);if(n.pl)for(const v of n.pl)nt.push(v==null?'nan':v)}
    const m={sr:o.sr,hop:o.hop,o0:o.o0,cv:Array.from(o.cv).join(','),notes:nt.join(',')};if(o.tm)m.tm=o.tm.map(q=>q[0]+','+q[1]).join(',');
    const keep=o.chs.map(a=>a.slice()),cv=o.cv.slice();
    return cppTmp('cpe',o.chs,o.sr,m).then(r=>{const out=[];for(let k=0;k<o.chs.length;k++){if(!r.parts['O'+k])throw new Error('cpe parts');out.push(r.parts['O'+k])}return out})
      .catch(()=>{CPP.st.fall++;const o2=Object.assign({},o,{chs:keep,cv});return _c(op,o2,[...keep.map(a=>a.buffer),cv.buffer])})}
  return _c.apply(this,arguments)}}
{const _d=cdvCall;cdvCall=function(op,chs,o){if(op!=='pitch'||!o||!o.wse||!chs||!chs.length||chs.length>2||!cppOn('Cdv','cx'))return _d.apply(this,arguments);
  const n=chs[0].length/o.sr,keep=chs.map(a=>a.slice());
  return cppTmp('cx',chs,o.sr,{pts:'0,0,'+n+','+n,q:0,st:o.semis||0,fm:o.fm||0,fk:true}).then(r=>{const out=[];for(let k=0;k<chs.length;k++){if(!r.parts['O'+k])throw new Error('cx parts');out.push(r.parts['O'+k])}return out})
    .catch(()=>{CPP.st.fall++;return _d(op,keep,o)})}}
/* ===== end task CPP ===== */
