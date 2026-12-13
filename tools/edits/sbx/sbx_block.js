/* ===== v1.319, task SBX (13 Dec 2026, Ilja: "Explain to me how Apple's music understanding works and how we can implement it here ... it can find
   certain loops for you that sound the same" / "Do we have a sample browser? If not, we should start to build it with this feature."):
   the listening engine of the Sample browser (task FT-F31). Every file in the library is listened to ONCE, in the background, and the result is
   kept in the browser's own index (IndexedDB 'fortuan-samples', entry.a), never again.
   - entry.a v2 = v1 (length, tempo, key, kind) + br brightness, pu punch, nz noise, lo low end (all 0..1), w character words,
     pk mini waveform (48 chars 0-9a-z), fp a 34-number sound fingerprint (12 mean + 6 spread cepstral bands = the tone colour,
     8 loudness steps over time = the shape, then centroid, roll-off, flatness, onsets per second, punch, crest, length, tonalness).
   - Find similar: distance between fingerprints, each number scaled by how much it varies across YOUR library (so it adapts to what you have).
   - Fits this song: the sample's key against the piano roll's scale (or the key the song's notes point to), its tempo against the song's.
   - Cost: nothing while idle; the analysis never runs while the song plays or records, or while the window is in the background, and it
     yields after every step (no step longer than ~15 ms). No loop, no timer, no canvas, no observer.
   Hook (on FT_HOOKS.sampleBrowser): similar, similarTo, analyseBuffer, fits, song, words, seed, fitOnly, sbxRun. Event 'sbxchange'.
   Off switch: UI.sbxX=false (then reload): the old v1 analysis comes back. ===== */
const SBX={on:()=>UI.sbxX!==false,run:false,seed:null,kind:false,sc:null,seedA:null,fit:false,ev:0,stats:null,songC:null,songT:0};
const SBX_V=2,SBX_NB=20,SBX_W=[['bright','br',.62,1],['dark','br',.3,-1],['punchy','pu',.6,1],['soft','pu',.22,-1],['noisy','nz',.42,1],['tonal','tn',.55,1],['bassy','lo',.42,1],['airy','ai',.2,1]];
/* the listening: mono, about 22 kHz, the first 20 s; 1024-point spectra (at most 300) and 10 ms loudness steps */
function sbxFeat(buf){const sr=buf.sampleRate,ch=buf.numberOfChannels,X0=buf.getChannelData(0),X1=ch>1?buf.getChannelData(1):null,f=Math.max(1,Math.round(sr/22050)),sr2=sr/f,
    n=Math.floor(Math.min(buf.length,sr*20)/f);if(n<256)return null;const y=new Float32Array(n);
  for(let i=0;i<n;i++){let s=0;for(let j=0;j<f;j++){const k=i*f+j;s+=X0[k]+(X1?X1[k]:X0[k])}y[i]=s/(2*f)}
  /* loudness steps of 10 ms: onsets, punch, crest, shape over time */
  const hw=Math.max(1,Math.round(sr2*.01)),nw=Math.floor(n/hw),db=new Float32Array(nw);let pk=0,ss=0;
  for(let w=0;w<nw;w++){let s=0;for(let i=w*hw,e=i+hw;i<e;i++){const v=y[i];s+=v*v;const a=v<0?-v:v;if(a>pk)pk=a}ss+=s;db[w]=10*Math.log10(s/hw+1e-12)}
  const rms=Math.sqrt(ss/Math.max(1,nw*hw));if(!(rms>1e-5))return null;const crest=Math.min(30,20*Math.log10(pk/rms+1e-9));
  let ons=0,last=-99,jumps=[];for(let w=1;w<nw;w++){const d=db[w]-Math.max(db[w-1],w>1?db[w-2]:-200);if(db[w]>-60){if(d>0)jumps.push(d);if(d>6&&w-last>4){ons++;last=w}}}
  jumps.sort((a,b)=>b-a);const jt=jumps.length?jumps[Math.min(jumps.length-1,Math.floor(jumps.length*.03))]:0,secs=n/sr2,onr=ons/secs;
  const env=[];{const P=8,mx=Math.max(...db);for(let p=0;p<P;p++){const a=Math.floor(p*nw/P),b=Math.max(a+1,Math.floor((p+1)*nw/P));let s=0;for(let w=a;w<b;w++)s+=Math.pow(10,db[w]/10);env.push(Math.max(-60,10*Math.log10(s/(b-a)+1e-12)-mx)/60)}}
  /* spectra: 20 log bands 40 Hz .. 11 kHz */
  const N=1024,H=N>>1,hop=Math.max(512,Math.floor((n-N)/300)),win=new Float32Array(N);for(let i=0;i<N;i++)win[i]=.5-.5*Math.cos(2*Math.PI*i/(N-1));
  const fmax=Math.min(11000,sr2/2-1),edge=[];for(let b=0;b<=SBX_NB;b++)edge.push(Math.max(1,Math.min(H,Math.round(40*Math.pow(fmax/40,b/SBX_NB)*N/sr2))));
  const re=new Float64Array(N),im=new Float64Array(N),cm=new Float64Array(12),cq=new Float64Array(12),L=new Float64Array(SBX_NB),Lsum=new Float64Array(SBX_NB);
  let fr=0,cen=0,rol=0,fla=0,ton=0,low=0,air=0,tot=0;const i150=Math.round(150*N/sr2),i6k=Math.round(6000*N/sr2);
  for(let o=0;o+N<=n;o+=hop){let e=0;for(let i=0;i<N;i++){const v=y[o+i];e+=v*v;re[i]=v*win[i];im[i]=0}if(e/N<1e-8)continue;fftIP(re,im);fr++;
    let S=0,SC=0,lg=0,mxp=0,lo=0,ai=0;for(let k=1;k<H;k++){const p=re[k]*re[k]+im[k]*im[k];S+=p;SC+=p*k;lg+=Math.log(p+1e-20);if(p>mxp)mxp=p;if(k<=i150)lo+=p;if(k>=i6k)ai+=p}
    if(!(S>0))continue;cen+=SC/S*sr2/N;fla+=Math.exp(lg/(H-1))/(S/(H-1));ton+=mxp/S;low+=lo/S;air+=ai/S;tot++;
    {let acc=0,th=S*.85,k=1;for(;k<H;k++){acc+=re[k]*re[k]+im[k]*im[k];if(acc>=th)break}rol+=k*sr2/N}
    for(let b=0;b<SBX_NB;b++){let s=0;for(let k=edge[b],e2=Math.max(edge[b]+1,edge[b+1]);k<e2;k++)s+=re[k]*re[k]+im[k]*im[k];L[b]=Math.log10(s+1e-12);Lsum[b]+=L[b]}
    for(let c=1;c<=12;c++){let s=0;for(let b=0;b<SBX_NB;b++)s+=L[b]*Math.cos(Math.PI*c*(b+.5)/SBX_NB);cm[c-1]+=s;cq[c-1]+=s*s}}
  if(!tot)return null;for(let c=0;c<12;c++){cm[c]/=tot;cq[c]=Math.sqrt(Math.max(0,cq[c]/tot-cm[c]*cm[c]))}
  cen/=tot;rol/=tot;fla/=tot;ton/=tot;low/=tot;air/=tot;
  const cl=v=>v<0?0:v>1?1:v,r3=v=>Math.round(v*1000)/1000,
    br=cl(Math.log2(Math.max(100,cen)/250)/Math.log2(5000/250)),pu=cl((jt-3)/22*.7+(crest-6)/18*.3),nz=cl(fla*3),lo2=cl(low*1.6),tn=cl(ton*4),ai2=cl(air*2.5);
  const fp=[...cm.map(v=>v/4),...[...cq].slice(0,6).map(v=>v/2),...env,Math.log2(Math.max(50,cen)/1000),Math.log2(Math.max(50,rol)/2000),fla*4,Math.log1p(onr),pu*2,crest/10,Math.log2(Math.max(.05,buf.duration)),tn*2].map(r3);
  return{br:r3(br),pu:r3(pu),nz:r3(nz),lo:r3(lo2),tn:r3(tn),ai:r3(ai2),fp}}
/* the pitch colour: 12 note classes (Goertzel on ~11 kHz audio, 16 frames of 4096, A2..C7: lower notes smear into their neighbours at this length), summing to 1; for Fits this song */
function sbxChroma(buf){const sr=buf.sampleRate,x=buf.getChannelData(0),f=Math.max(1,Math.round(sr/11025)),sr2=sr/f,n=Math.floor(Math.min(buf.length,sr*30)/f);if(n<2048)return null;
  const y=new Float32Array(n);for(let i=0;i<n;i++){let s=0;for(let j=0;j<f;j++)s+=x[i*f+j];y[i]=s/f}
  const N=Math.min(4096,n),co=[];for(let m=45;m<=96;m++){const fr=440*Math.pow(2,(m-69)/12);co.push([m%12,2*Math.cos(2*Math.PI*fr/sr2)])}
  const ch=new Float64Array(12),z=new Float32Array(N),st=Math.max(N,Math.floor((n-N)/16));let fl=0;
  for(let o=0;o+N<=n&&fl<16;o+=st){let e=0;for(let i=0;i<N;i++){const v=y[o+i];e+=v*v;z[i]=v*(.5-.5*Math.cos(2*Math.PI*i/(N-1)))}if(e/N<1e-8)continue;fl++;
    for(const[pc,c]of co){let s1=0,s2=0;for(let i=0;i<N;i++){const s0=z[i]+c*s1-s2;s2=s1;s1=s0}ch[pc]+=Math.sqrt(Math.max(0,s1*s1+s2*s2-c*s1*s2))/N}}
  let sum=0;for(let i=0;i<12;i++)sum+=ch[i];if(!fl||!(sum>0))return null;return[...ch].map(v=>Math.round(v/sum*100)/100)}
/* the mini waveform: 48 peaks over the whole file, 0..35 each, one character */
function sbxPeaks(buf){const x=buf.getChannelData(0),x1=buf.numberOfChannels>1?buf.getChannelData(1):null,n=buf.length,P=48,st=Math.max(1,Math.floor(n/P/400)),v=new Float32Array(P);let mx=1e-9;
  for(let p=0;p<P;p++){const a=Math.floor(p*n/P),b=Math.floor((p+1)*n/P);let m=0;for(let i=a;i<b;i+=st){const q=Math.max(Math.abs(x[i]),x1?Math.abs(x1[i]):0);if(q>m)m=q}v[p]=m;if(m>mx)mx=m}
  let s='';for(let p=0;p<P;p++)s+=Math.round(Math.sqrt(v[p]/mx)*35).toString(36);return s}
function sbxWords(a){const w=[];for(const[n,k,t,d]of SBX_W){const v=a[k];if(v==null)continue;const x=d>0?v-t:t-v;if(x>0)w.push([n,x])}
  w.sort((p,q)=>q[1]-p[1]);const o=w.map(p=>p[0]).filter((n,i,A)=>!(n==='soft'&&A.includes('punchy'))&&!(n==='dark'&&A.includes('bright')));return o.slice(0,3)}
/* one file, in small steps (each yields): decode, key, tempo, then the listening */
async function sbxAnalyseFile(e,f){if(f.size>24e6)return{v:SBX_V,d:0,b:0,k:null,t:'long'};let buf;
  try{const oc=FTA.oc||(FTA.oc=new OfflineAudioContext(1,1,44100));buf=await oc.decodeAudioData(await f.arrayBuffer())}catch(x){return{v:SBX_V,d:0,b:0,k:null,t:'?'}}
  if(!sbxIdle())return null;await ftsbTick();let k=null,t=null;try{k=ftsbChroma(buf)}catch(x){}await ftsbTick();try{t=ftsbTempo(buf,e.n)}catch(x){}await ftsbTick();
  let F=null,ch=null;try{F=sbxFeat(buf)}catch(x){}await ftsbTick();try{ch=sbxChroma(buf)}catch(x){}await ftsbTick();if(!sbxIdle())return null;
  return sbxAnalyseBuffer(buf,e.n,{k,t,F,ch})}
/* the same for any AudioBuffer (a clip, a Sampler pad): no IndexedDB, no file */
function sbxAnalyseBuffer(buf,name,pre){pre=pre||{};let k=pre.k,t=pre.t;if(k===undefined){try{k=ftsbChroma(buf)}catch(x){k=null}}if(t===undefined){try{t=ftsbTempo(buf,name||'')}catch(x){t=null}}
  const d=buf.duration,kind=ftsbKind(name||'',d,t),a={v:SBX_V,d:Math.round(d*100)/100,b:t&&kind!=='one-shot'?t.b:0,bs:t&&kind!=='one-shot'?t.bs:'',k,t:kind};
  let F=pre.F;if(F===undefined)try{F=sbxFeat(buf)}catch(x){F=null;console.warn('task SBX feat',x)}a.ch=pre.ch;if(a.ch===undefined)try{a.ch=sbxChroma(buf)}catch(x){a.ch=null}if(F){Object.assign(a,F);a.w=sbxWords(a)}else a.w=[];try{a.pk=sbxPeaks(buf)}catch(x){}return a}
const sbxIdle=()=>!play.on&&!(typeof REC!=='undefined'&&REC&&REC.on)&&!document.hidden;
const sbxTodo=e=>!(e.a&&e.a.v>=SBX_V)&&!FTA.skip.has(e.k);
function sbxEvent(force){const t=performance.now();if(!force&&t-SBX.ev<1000)return;SBX.ev=t;SBX.stats=null;try{window.dispatchEvent(new CustomEvent('sbxchange'))}catch(x){}}
/* the background run: every file without a v2 listening, until done, paused while playing (resumes on stop, on open, after a scan) */
async function sbxRun(){if(!SBX.on()||SBX.run||FTSB.busy)return false;if(!sbxIdle())return false;const L=FTSB.files.filter(sbxTodo);if(!L.length)return true;
  SBX.run=true;FTA.run=true;FTA.stop=false;FTA.msg='';let batch=[],n=0;const flush=()=>{if(batch.length){ftsbPut('files',batch);batch=[]}};
  try{for(const e of L){if(FTA.stop||FTSB.busy||!sbxIdle()||!FTSB.files.includes(e))break;const f=await ftsbFileQ(e);
      if(f===undefined){FTA.skip.add(e.k);FTA.msg='Allow reading “'+((FTSB.dirs.find(d=>d.id===e.d)||{}).name||'the folder')+'” to analyse it.';continue}
      const a=f?await sbxAnalyseFile(e,f):{v:SBX_V,d:0,b:0,k:null,t:'?'};if(!a)break;e.a=a;batch.push(e);n++;if(batch.length>=20)flush();
      if(n%4===0){ftsbPaint(true);ftsbAnPaint();sbxEvent()}await ftsbTick()}}catch(x){console.warn('task SBX run',x)}
  flush();SBX.run=false;FTA.run=false;SBX.stats=null;ftsbRun();ftsbPaint();ftsbPvPaint();sbxEvent(true);return true}
/* Find similar: z-scored fingerprints, weighted (tone colour 1, spread .6, shape .8, the single numbers 1, length .5) */
const SBX_FW=(()=>{const w=[];for(let i=0;i<12;i++)w.push(i<6?1:.7);for(let i=0;i<6;i++)w.push(.6);for(let i=0;i<8;i++)w.push(.8);w.push(1.2,.8,1,1,1,.7,.5,.8);return w})();
function sbxStats(){if(SBX.stats)return SBX.stats;const D=SBX_FW.length,m=new Float64Array(D),q=new Float64Array(D);let c=0;
  for(const e of FTSB.files){const f=e.a&&e.a.fp;if(!f||f.length!==D)continue;c++;for(let i=0;i<D;i++){m[i]+=f[i];q[i]+=f[i]*f[i]}}
  const sd=new Float64Array(D);for(let i=0;i<D;i++){if(c){m[i]/=c;sd[i]=Math.sqrt(Math.max(0,q[i]/c-m[i]*m[i]))}sd[i]=Math.max(sd[i],.08)}
  return SBX.stats={m,sd,c}}
function sbxDist(a,b,st){let s=0,w=0;for(let i=0;i<a.length;i++){const d=(a[i]-b[i])/st.sd[i];s+=SBX_FW[i]*d*d;w+=SBX_FW[i]}return Math.sqrt(s/w)}
const sbxKindG=t=>t==='one-shot'?1:t==='loop'?2:3;
function sbxSimilarTo(a,o){o=o||{};const n=o.n||60,st=sbxStats(),out=[];if(!a||!a.fp)return out;
  for(const e of FTSB.files){if(o.not&&e.k===o.not)continue;const f=e.a&&e.a.fp;if(!f||f.length!==a.fp.length)continue;if(o.kind&&sbxKindG(e.a.t)!==sbxKindG(a.t))continue;
    const d=sbxDist(a.fp,f,st);out.push({e,s:Math.round(Math.exp(-d*d/2)*1000)/1000})}
  out.sort((p,q)=>q.s-p.s);return out.slice(0,n)}
function sbxSimilar(x,o){const e=typeof x==='string'?FTSB.files.find(f=>f.k===x):x;if(!e||!e.a)return[];return sbxSimilarTo(e.a,Object.assign({not:e.k},o||{}))}
/* the song: tempo, and its key from the piano roll's scale, else from the notes of every MIDI clip (Krumhansl profiles) */
function sbxSong(){const t=performance.now();if(SBX.songC&&t-SBX.songT<1500)return SBX.songC;let key=null,src=null;
  {const h=new Float64Array(12);let c=0;for(const tr of S.tracks||[])for(const cl of tr.clips||[])for(const nn of cl.notes||[]){h[((nn.p|0)%12+12)%12]+=Math.min(4,nn.l||.25);c++}
    if(c>=8){const cor=(p,r)=>{let a=0,b=0,d=0,mp=0,mc=0;for(let i=0;i<12;i++){mp+=p[i];mc+=h[(i+r)%12]}mp/=12;mc/=12;for(let i=0;i<12;i++){const u=p[i]-mp,v=h[(i+r)%12]-mc;a+=u*v;b+=u*u;d+=v*v}return a/Math.sqrt(b*d||1)};
      let best=null;for(let r=0;r<12;r++)for(const[p,m]of[[FTA_MAJ,0],[FTA_MIN,1]]){const q=cor(p,r);if(!best||q>best.c)best={r,m,c:q}}if(best&&best.c>=.55){key={r:best.r,m:best.m};src='notes'}}}
  if(!key)try{if(typeof PR!=='undefined'&&PR&&PR.scale&&PR.scale!=='none'&&SCALES[PR.scale]){key={r:PR.root|0,m:/minor|dorian/.test(PR.scale)?1:0};src='piano roll'}}catch(x){}
  SBX.songT=t;return SBX.songC={bpm:S.bpm||120,key,src}}
const sbxSet=k=>{const r=k.m===1?(k.r+3)%12:k.r;return new Set([0,2,4,5,7,9,11].map(i=>(r+i)%12))};
function sbxFits(e,song){song=song||sbxSong();const a=e&&e.a;if(!a)return{s:.5,key:null,tempo:null,why:'not analysed yet'};let ks=null,ts=null;const why=[];
  if(song.key){const sk=sbxSet(song.key),kn=FTA_NOTE[song.key.r]+(song.key.m?'m':''),ch=a.ch;
    if(!a.k||a.nz>.45){/* no key heard (drums, noise): neutral */}
    else if(ch){let inn=0;for(let i=0;i<12;i++)if(sk.has(i))inn+=ch[i];ks=Math.max(0,Math.min(1,(inn-.6)/.15));why.push(ftaKeyName(a.k)+(ks>=.6?' fits ':ks>=.3?' is close to ':' clashes with ')+kn)}
    else{const ss=a.k.m===2?new Set([a.k.r]):sbxSet(a.k);let c=0;for(const p of ss)if(sk.has(p))c++;ks=c/ss.size>=.99?1:c/ss.size>=.85?.6:0;why.push(ftaKeyName(a.k)+(ks>=.6?' fits ':' clashes with ')+kn)}}
  if(a.b&&a.t!=='one-shot'){let r=song.bpm/a.b;while(r>1.5)r/=2;while(r<.75)r*=2;const dv=Math.abs(r-1);ts=Math.max(0,1-dv/.12);why.push(Math.round(a.b)+' BPM'+(dv<=.03?' matches':dv<=.08?' is near':' is far from')+' '+Math.round(song.bpm))}
  const P=[ks,ts].filter(v=>v!=null),s=P.length?P.reduce((p,q)=>p+q,0)/P.length:.5;
  return{s:Math.round(s*100)/100,key:ks==null?null:ks>=.6,tempo:ts==null?null:ts>=.66,why:why.join(', ')||(song.key?'no key or tempo in this file':'the song has no key yet (set a scale in the piano roll)')}}
function sbxWordList(){const m=new Map();for(const e of FTSB.files)for(const w of(e.a&&e.a.w)||[])m.set(w,(m.get(w)||0)+1);return[...m.entries()].sort((a,b)=>b[1]-a[1]).map(p=>p[0])}
/* the list in the Sample browser: a seed ranks it by likeness, "Fits this song" keeps the files that fit */
function sbxApply(){if(!SBX.on())return;const song=SBX.fit?sbxSong():null;let R=FTSB.res;
  if(SBX.fit)R=R.filter(e=>{const f=sbxFits(e,song);return f.key!==false&&f.tempo!==false&&e.a});
  if(SBX.seedA){const sc=new Map(sbxSimilarTo(SBX.seedA,{n:1e9,not:SBX.seed&&SBX.seed.k,kind:SBX.kind}).map(p=>[p.e.k,p.s]));R=R.filter(e=>sc.has(e.k)).sort((p,q)=>sc.get(q.k)-sc.get(p.k));SBX.sc=sc}else SBX.sc=null;
  FTSB.res=R}
function sbxSeed(x,o){SBX.kind=!!(o&&o.kind);if(!x){SBX.seed=null;SBX.seedA=null}else if(x.fp&&!x.k){SBX.seed=null;SBX.seedA=x}else{const e=typeof x==='string'?FTSB.files.find(f=>f.k===x):x;if(!e||!e.a||!e.a.fp)return false;SBX.seed=e;SBX.seedA=e.a}
  ftsbRun();ftsbPaint();sbxBar();return true}
function sbxFitOnly(v){SBX.fit=!!v;ftsbRun();ftsbPaint();sbxBar();return SBX.fit}
/* in the old window (until the drawer's Samples tab, task SBD, replaces it): a line above the list and a right-click menu on a row */
function sbxBar(){const el=FTSB.el;if(!el||!SBX.on())return;let b=el.querySelector('.sbxb');if(!b){const L=el.querySelector('[data-a="list"]');if(!L)return;b=document.createElement('div');b.className='sbxb';
    b.style.cssText='display:flex;gap:8px;align-items:center;flex-wrap:wrap;min-height:24px;color:var(--tm-mut,#9f9fab)';L.parentNode.insertBefore(b,L);
    b.addEventListener('click',e=>{const t=e.target.closest('[data-sbx]');if(!t)return;if(t.dataset.sbx==='fit')sbxFitOnly(!SBX.fit);else if(t.dataset.sbx==='unseed')sbxSeed(null)})}
  const so=sbxSong(),kn=so.key?FTA_NOTE[so.key.r]+(so.key.m?'m':''):'';
  b.innerHTML=`<label style="display:inline-flex;gap:5px;align-items:center;cursor:pointer" title="Only files whose key and tempo suit the song (${esc(kn?kn+' from the '+so.src:'no key yet: set a scale in the piano roll')}, ${Math.round(so.bpm)} BPM)"><input type="checkbox" data-sbx="fit"${SBX.fit?' checked':''} style="width:14px;height:14px;min-height:0;margin:0"> Fits this song <small>${esc(kn?kn+' · ':'')}${Math.round(so.bpm)} BPM</small></label>`
   +(SBX.seedA?`<span style="color:var(--tm-ink,#ececf1)">Similar to <b>${esc(SBX.seed?SBX.seed.n.replace(/\.[^.]+$/,''):'the clip')}</b></span><button data-sbx="unseed" style="min-height:20px;padding:0 8px" title="Show the whole list again">✕</button>`:'<span>Right-click a file: Find similar</span>')}
function sbxRowMenu(e){const r=e.target.closest&&e.target.closest('.ftsbr');if(!r||!FTSB.el.contains(r))return;const en=FTSB.res[+r.dataset.i];if(!en)return;e.preventDefault();e.stopPropagation();FTSB.sel=en;ftsbPaint();
  const a=en.a,fi=a?sbxFits(en):null,m=ftsbMeta(en.k);
  openMenu(e.clientX,e.clientY,[{head:en.n.replace(/\.[^.]+$/,'')+(a&&a.w&&a.w.length?' · '+a.w.join(', '):'')},
    {label:'Find similar',dis:!(a&&a.fp),act:()=>sbxSeed(en,{kind:false})},{label:'Find similar, same kind only ('+(a?a.t:'')+')',dis:!(a&&a.fp),act:()=>sbxSeed(en,{kind:true})},
    {label:fi?'Fits this song: '+(fi.s>=.66?'yes':fi.s>=.4?'partly':'no')+' ('+fi.why+')':'Fits this song: not analysed yet',dis:true},
    {label:m.f?'Remove from favourites':'Add to favourites',act:()=>ftsbSetMeta(en.k,{f:m.f?0:1})},
    {label:'Preview',act:()=>ftsbPvPlay(en)},{label:'To a track',act:()=>ftsbUse(en,'track')},{label:'To Sampler',act:()=>ftsbUse(en,'sampler')}])}
function sbxInit(){if(!SBX.on())return;
  {const _r=ftsbRun;ftsbRun=function(){const v=_r.apply(this,arguments);try{sbxApply()}catch(x){console.warn('task SBX apply',x)}return v}}
  {const _a=ftsbAnRun;ftsbAnRun=function(){if(!SBX.on())return _a.apply(this,arguments);return sbxRun()}}
  {const _b=ftsbBuild;ftsbBuild=function(){const had=!!FTSB.el,el=_b.apply(this,arguments);if(!had&&el){el.addEventListener('contextmenu',sbxRowMenu);sbxBar()}return el}}
  {const _p=ftsbPaint;ftsbPaint=function(light){const v=_p.apply(this,arguments);if(light!==true)sbxBar();if(SBX.sc&&FTSB.el&&!FTSB.el.hidden){for(const r of FTSB.el.querySelectorAll('.ftsbr')){const e=FTSB.res[+r.dataset.i],s=e&&SBX.sc.get(e.k);if(s!=null){const n=r.querySelector('.n small');if(n&&!n.dataset.sbx){n.dataset.sbx=1;n.textContent=Math.round(s*100)+' % alike · '+n.textContent}}}}return v}}
  {const _s=stop;stop=function(){const v=_s.apply(this,arguments);if(ftsbLoaded&&FTSB.files.some(sbxTodo))setTimeout(sbxRun,400);return v}}
  Object.assign(FT_HOOKS.sampleBrowser,{similar:sbxSimilar,similarTo:sbxSimilarTo,analyseBuffer:sbxAnalyseBuffer,fits:sbxFits,song:sbxSong,words:sbxWordList,seed:sbxSeed,fitOnly:sbxFitOnly,sbxRun,sbx:SBX})}
try{sbxInit()}catch(e){console.warn('task SBX',e)}
/* ===== end task SBX ===== */
