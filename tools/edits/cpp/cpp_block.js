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
const CPP={minFrames:262144,q:new Map(),pend:new WeakSet(),no:false,st:{jobs:0,ms:0,engMs:0,fall:0,sent:0,sentMB:0,err:''}};
function cppApi(){const A=typeof nbApi==='function'?nbApi():null;return A&&typeof A.job==='function'?A:null}
function cppOn(stage){return UI.cppX!==false&&UI['cpp'+stage]!==false&&!CPP.no&&typeof NBE==='object'&&NBE.on&&!!cppApi()}
function cppStat(){return Object.assign({on:cppOn('Wave'),pendingKeys:CPP.q.size},CPP.st)}
/* one engine job for a buffer; jobs for the same buffer queue behind each other, so its audio is sent only once */
function cppJob(kind,buf,o){const key=nbKey(buf),prev=CPP.q.get(key)||Promise.resolve();
  const p=prev.catch(()=>{}).then(async()=>{const A=cppApi();if(!A)throw new Error('no engine');const t0=performance.now();
    const ch=()=>{const a=[];for(let i=0;i<Math.min(2,buf.numberOfChannels);i++)a.push(buf.getChannelData(i));return a};
    const known=NBE.sentKeys&&NBE.sentKeys.has(key);let r=await A.job(kind,known?{key,sr:buf.sampleRate}:{key,sr:buf.sampleRate,ch:ch()},o);
    if(r&&!r.ok&&r.need){r=await A.job(kind,{key,sr:buf.sampleRate,ch:ch()},o)}
    if(!r||!r.ok){const er=String(r&&r.error||'no answer');CPP.st.err=er;if(/unknown command|unknown job/.test(er))CPP.no=true;throw new Error(er)}
    if(!known){NBE.sentKeys.add(key);CPP.st.sent++;CPP.st.sentMB+=buf.length*Math.min(2,buf.numberOfChannels)*4/1048576}
    CPP.st.jobs++;CPP.st.ms+=performance.now()-t0;CPP.st.engMs+=+r.ms||0;return r});
  CPP.q.set(key,p);p.then(()=>{if(CPP.q.get(key)===p)CPP.q.delete(key)},()=>{if(CPP.q.get(key)===p)CPP.q.delete(key)});return p}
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
/* ===== end task CPP ===== */
