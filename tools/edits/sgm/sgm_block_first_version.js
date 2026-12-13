/* ===================== more stem models: the model picker (task SGM, 13 Dec 2026, lane R; Ilja: "a drop-down menu ... which one is better at what") =====================
   Research doc: https://claude.ai/artifact/1EQ3i3dx9QeuxW8r3d8QAC. Ilja picked the whole starter set; Fortuan is open source and not sold.
   Spectrogram models (BS-RoFormer SW, Mel-Band RoFormer Kim, the aufr33/viperx karaoke Mel-Band) run in their own worker with
   onnxruntime-web 1.26: WebGPU first (the fp16 file when the GPU has shader-f16, else the fp32 file), the CPU (WASM, fp32 file) only
   when there is no WebGPU. The STFT and iSTFT run in the worker (unblend's ONNX contract, github.com/Ryan5453/unblend onnx.md):
   chunks every 3/4 of the model's segment, triangular weights, the short last chunk widened around its centre (unblend's
   apply_model with shifts=0; checked against it: SCNet 87-133 dB, STFT 136 dB, iSTFT 160 dB). The lanes get the same {t:'cols'}
   messages as HTDemucs. Nothing loads, asks the GPU or runs until the Split sheet opens / Split is pressed. */
const SGM_UB='https://huggingface.co/Ryan5453/unblend/resolve/6a39938a4d3bf16e243ce826f2b9e76a8a18a4f7/',SGM_KA='https://huggingface.co/Project42/mel-band-roformer-karaoke-webgpu/resolve/e369d3adb9ee3118159ea7a2842f1d2d9cdc817d/',SGM_ORT='https://cdn.jsdelivr.net/npm/onnxruntime-web@1.26.0/dist/';
Object.assign(NEUM,{
 vox:{fam:'rf',url16:SGM_UB+'melband_roformer_kim_fp16.onnx',url32:SGM_UB+'melband_roformer_kim_fp32.onnx',mb16:452,mb32:902,stems:['Vocals','Instrumental'],cols:['#ff6bb5','#3ecf8e'],M:{L:352800,nfft:2048,hop:441,win:'hann',norm:false,ns:1,comp:true}},
 sw6:{fam:'rf',url16:SGM_UB+'bs_roformer_sw_fp16.onnx',url32:SGM_UB+'bs_roformer_sw_fp32.onnx',mb16:335,mb32:668,stems:['Bass','Drums','Other','Vocals','Guitar','Piano'],cols:['#4c8dff','#f5c84c','#3ecf8e','#ff6bb5','#ff9a3c','#b583ff'],M:{L:588800,nfft:2048,hop:512,win:'hann',norm:false,ns:6}},
 kar:{fam:'rf',url16:SGM_KA+'model_fp16.onnx',url32:SGM_KA+'model.onnx',mb16:439,mb32:876,stems:['Lead vocal','Backing vocals'],cols:['#ff6bb5','#c58cff'],M:{L:352800,nfft:2048,hop:441,win:'hann',norm:false,ns:1,comp:true,pack:'kara'}}});
for(const k of['vox','sw6','kar']){const M=NEUM[k];M.url=M.url16;M.mb=M.mb16}
/* the dropdown: [group, [key, label, model, best for]] */
const SGM_LIST=[['Split a song',[
  ['n4','Balanced · 4 stems','Demucs v4 by Meta','A solid all-rounder: drums, bass, vocals and the rest.'],
  ['n6','Balanced · 6 stems','Demucs v4 6s by Meta','Adds guitar and piano. Guitar is usable; piano often has artifacts.'],
  ['vox','Clean vocals','Mel-Band RoFormer (Kim)','The cleanest acapella and instrumental: for remixes, samples and backing tracks.'],
  ['sw6','Best quality · 6 stems','BS-RoFormer SW','The cleanest drums and bass, plus guitar and piano. Bigger and slower; fastest with a graphics chip.'],
  ['quick','Quick (sketch)','Built in','Instant and rough: for finding a loop or an idea. Other instruments leak in.']]],
 ['Tools',[['kar','Karaoke: lead and backing vocals','Mel-Band RoFormer karaoke (aufr33, viperx)','Splits a vocal into the lead and the backing vocals. Best on a vocal stem.']]]];
function sgmInfo(k){for(const[,a]of SGM_LIST)for(const r of a)if(r[0]===k)return{k,label:r[1],model:r[2],best:r[3]};return{k,label:k,model:k,best:''}}
function sgmLabel(k){return k==='quick'?'Quick split':k==='n4'?'HTDemucs 4 stems':k==='n6'?'HTDemucs 6 stems':sgmInfo(k).model}
let SGM_GPU=null;
function sgmGpu(){return SGM_GPU||(SGM_GPU=(async()=>{try{if(!navigator.gpu)return null;const a=await navigator.gpu.requestAdapter();return a?{f16:a.features.has('shader-f16')}:null}catch(e){return null}})())}
async function sgmPlan(k){const M=NEUM[k];if(!M||M.fam!=='rf')return M;const g=await sgmGpu(),f16=!!(g&&g.f16);M.ep=g?'webgpu':'wasm';M.url=f16?M.url16:M.url32;M.mb=f16?M.mb16:M.mb32;return M}
function sgmFFT(n){/* radix-2 complex FFT tables for size n; returns fwd(re,im) in place */
 const lg=Math.log2(n)|0,rev=new Uint32Array(n),cs=new Float64Array(n/2),sn=new Float64Array(n/2);
 for(let i=0;i<n;i++){let r=0,x=i;for(let b=0;b<lg;b++){r=(r<<1)|(x&1);x>>=1}rev[i]=r}
 for(let i=0;i<n/2;i++){cs[i]=Math.cos(2*Math.PI*i/n);sn[i]=-Math.sin(2*Math.PI*i/n)}
 return(re,im)=>{for(let i=0;i<n;i++){const j=rev[i];if(j>i){let t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t}}
  for(let sz=2;sz<=n;sz<<=1){const h=sz>>1,st=n/sz;for(let s=0;s<n;s+=sz)for(let k=0;k<h;k++){const a=s+k,b=a+h,wr=cs[k*st],wi=sn[k*st],xr=re[b]*wr-im[b]*wi,xi=re[b]*wi+im[b]*wr;re[b]=re[a]-xr;im[b]=im[a]-xi;re[a]+=xr;im[a]+=xi}}}}
function sgmSetup(M){/* M: {L (segment samples the graph takes), logical (chunk length before SCNet padding), nfft, hop, win:'hann'|'none', norm:bool} */
 const N=M.nfft,F=N/2+1,T=1+Math.floor(M.L/M.hop),w=new Float64Array(N);for(let i=0;i<N;i++)w[i]=M.win==='none'?1:.5-.5*Math.cos(2*Math.PI*i/N);
 const P=N>>1,PL=M.L+2*P,env=new Float64Array(PL);for(let t=0;t<T;t++)for(let i=0;i<N;i++)env[t*M.hop+i]+=w[i]*w[i];
 return{N,F,T,w,P,env,fft:sgmFFT(N),re:new Float64Array(N),im:new Float64Array(N),pad:new Float64Array(PL),acc:new Float64Array(PL),sc:M.norm?1/Math.sqrt(N):1}}
/* x: Float32Array(L) one channel -> writes re/im into outR/outI at [off + f*T + t] */
function sgmStft(S,x,L,outR,outI,off){const{N,F,T,w,P,pad,re,im,fft,sc}=S;
 for(let i=0;i<L+2*P;i++){let j=i-P;if(L>1){const p=2*(L-1);j=((j%p)+p)%p;if(j>=L)j=p-j}else j=0;pad[i]=x[j]}
 for(let t=0;t<T;t++){const b=t*S.hop0;for(let i=0;i<N;i++){re[i]=pad[b+i]*w[i];im[i]=0}fft(re,im);for(let f=0;f<F;f++){outR[off+f*T+t]=re[f]*sc;outI[off+f*T+t]=im[f]*sc}}}
/* inverse of one channel: spec at [off + f*T + t] -> y Float32Array(L) */
function sgmIstft(S,R,I,off,L,y){const{N,F,T,w,P,re,im,fft,acc,env,sc}=S;acc.fill(0);
 for(let t=0;t<T;t++){for(let f=0;f<F;f++){re[f]=R[off+f*T+t]/sc;im[f]=-I[off+f*T+t]/sc}im[0]=0;im[F-1]=0;for(let f=1;f<N-F+1;f++){re[N-f]=re[f];im[N-f]=-im[f]}/* irfft ignores the imaginary part of the DC and Nyquist bins, as torch.istft does */
  fft(re,im);const b=t*S.hop0;for(let i=0;i<N;i++)acc[b+i]+=re[i]/N*w[i]}/* conj -> fft -> conj (real part) = ifft*N */
 for(let i=0;i<L;i++){const e=env[i+P];y[i]=e>1e-11?acc[i+P]/e:0}}
/* Separate a whole stereo track. sess.run must take {spec_real, spec_imag} [1,2,F,T] and give out_spec_* [1,S,2,F,T].
   Mirrors unblend's apply_model with shifts=0: chunks every floor(Lc*0.75), triangular weights, short last chunk widened around its centre.
   ns: number of graph stems; comp: the graph emits stem 0 only and 'rest' = mix - stem 0. keep[k]: which output stems to build.
   onChunk(i, nc, outs, wsum, fe) is called after each chunk (fe = samples final so far). Returns outs[k] = [L,R] Float32Array or null. */
async function sgmSep(M,run,Lch,Rch,keep,onChunk,stopped){
 const S=sgmSetup(M);S.hop0=M.hop;const total=Lch.length,Lc=M.logical||M.L,padS=M.L-Lc,ST=Math.floor(Lc*.75),nso=M.comp?2:M.ns,F=S.F,T=S.T;
 const wt=new Float32Array(Lc),half=Lc>>1,pk=Math.max(half,Lc-half);for(let i=0;i<Lc;i++)wt[i]=(i<half?i+1:Lc-i)/pk;
 const outs=[];for(let k=0;k<nso;k++)outs.push(keep[k]?[new Float32Array(total),new Float32Array(total)]:null);const ws=new Float32Array(total);
 const xr=new Float32Array(2*F*T),xi=new Float32Array(2*F*T),seg=[new Float32Array(M.L),new Float32Array(M.L)],y=new Float32Array(M.L);
 const starts=[];for(let s=0;s<total;s+=ST)starts.push(s);if(!starts.length)starts.push(0);
 for(let ci=0;ci<starts.length;ci++){if(stopped&&stopped())throw Object.assign(new Error('stopped'),{stopped:true});
  const s0=starts[ci],cl=Math.min(Lc,total-s0),d=Lc-cl,a0=s0-(d>>1);
  for(let c=0;c<2;c++){const X=c?Rch:Lch,G=seg[c];G.fill(0);for(let i=0;i<Lc;i++){const q=a0+i;G[i]=q>=0&&q<total?X[q]:0}sgmStft(S,G,M.L,xr,xi,c*F*T)}
  const r=await run(xr,xi,F,T),OR=r[0],OI=r[1];
  for(let k=0;k<nso;k++){if(!outs[k])continue;
   for(let c=0;c<2;c++){let Y;if(M.comp&&k===1){sgmIstft(S,OR,OI,c*F*T,M.L,y);const G=seg[c];for(let i=0;i<M.L;i++)y[i]=G[i]-y[i];Y=y}else{sgmIstft(S,OR,OI,(k*2+c)*F*T,M.L,y);Y=y}
    const D=outs[k][c],o=d>>1;for(let i=0;i<cl;i++)D[s0+i]+=Y[o+i]*wt[i]}}
  for(let i=0;i<cl;i++)ws[s0+i]+=wt[i];
  if(onChunk)await onChunk(ci,starts.length,outs,ws,ci===starts.length-1?total:Math.min(total,starts[ci+1]||total),s0+cl)}
 for(const O of outs){if(!O)continue;for(const D of O)for(let i=0;i<total;i++)D[i]/=Math.max(ws[i],1e-8)}return outs}
const SGMW=`${sgColsOf.toString()}
${sgColEnds.toString()}
${sgmFFT.toString()}
${sgmSetup.toString()}
${sgmStft.toString()}
${sgmIstft.toString()}
${sgmSep.toString()}
let ortm=null,sess=null,cur='';
async function getModel(url){const c=await caches.open('audiolab-models');let r=await c.match(url);if(r){postMessage({t:'st',m:'cached'});return new Uint8Array(await r.arrayBuffer())}
 const res=await fetch(url);if(!res.ok)throw new Error('model download failed ('+res.status+')');const len=+res.headers.get('content-length')||0,rd=res.body.getReader(),parts=[];let got=0,last=0;
 for(;;){const{done,value}=await rd.read();if(done)break;parts.push(value);got+=value.length;const now=Date.now();if(now-last>300){last=now;postMessage({t:'dl',p:len?got/len:0,mb:got/1048576})}}
 const all=new Uint8Array(got);let o=0;for(const p of parts){all.set(p,o);o+=p.length}parts.length=0;try{await c.put(url,new Response(all))}catch(e){}return all}
onmessage=async e=>{const d=e.data;try{
 if(!ortm){importScripts(d.base+'ort.min.js');ortm=self.ort;ortm.env.wasm.wasmPaths=d.base;ortm.env.wasm.numThreads=self.crossOriginIsolated?Math.min(8,d.cores||4):1}
 if(cur!==d.url+d.ep){if(sess){try{await sess.release()}catch(x){}sess=null;cur=''}let m=await getModel(d.url);postMessage({t:'st',m:'init'});
  sess=await ortm.InferenceSession.create(m,{executionProviders:[d.ep],graphOptimizationLevel:'all'});m=null;cur=d.url+d.ep}
 const M=d.M,F=M.nfft/2+1,T=1+Math.floor(M.L/M.hop),n=F*T,keep=d.keep,cw=d.cw|0,total=d.L.length,KS=keep.map((k,j)=>k?j:-1).filter(j=>j>=0);
 const run=M.pack==='kara'?async(xr,xi)=>{/* the karaoke file: input [1,T,4F] frames-major, (2f+ch)*2+re/im; output one complex mask [1,1,2F,T,2] for the lead */
   const inp=new Float32Array(4*n);for(let c=0;c<2;c++)for(let f=0;f<F;f++)for(let t=0;t<T;t++){const s=c*n+f*T+t,o=t*4*F+(2*f+c)*2;inp[o]=xr[s];inp[o+1]=xi[s]}
   const r=await sess.run({[sess.inputNames[0]]:new ortm.Tensor('float32',inp,[1,T,4*F])}),mk=r[sess.outputNames[0]].data,OR=new Float32Array(2*n),OI=new Float32Array(2*n);
   for(let c=0;c<2;c++)for(let f=0;f<F;f++)for(let t=0;t<T;t++){const s=c*n+f*T+t,q=((2*f+c)*T+t)*2,a=xr[s],b=xi[s],p=mk[q],v=mk[q+1];OR[s]=a*p-b*v;OI[s]=a*v+b*p}return[OR,OI]}
  :async(xr,xi)=>{const r=await sess.run({spec_real:new ortm.Tensor('float32',xr,[1,2,F,T]),spec_imag:new ortm.Tensor('float32',xi,[1,2,F,T])});return[r.out_spec_real.data,r.out_spec_imag.data]};
 postMessage({t:'st',m:'run'});let fc=0,fe0=0;
 const outs=await sgmSep(M,run,d.L,d.R,keep,(i,nc,O,ws,fe,pe)=>{if(cw){const E=sgColEnds(total,cw,fc,fe,pe),k=E[1]-fc,cols=new Uint8Array(KS.length*96*Math.max(0,k));
   if(k>0)KS.forEach((s,j)=>{const A=O[s][0],B=O[s][1];sgColsOf(q=>(A[q]+B[q])*.5/Math.max(ws[q],1e-8),total,44100,cw,fc,E[1],cols,j*96*k,k)});
   postMessage({t:'cols',i,n:nc,s0:fe0,s1:fe,pe,fin:[fc,E[0]],prov:[E[0],E[1]],rows:96,ns:KS.length,cw,cols},[cols.buffer]);fc=E[0];fe0=fe}postMessage({t:'p',p:(i+1)/nc})});
 const tr=[];for(const O of outs){if(!O)continue;for(const D of O)tr.push(D.buffer)}postMessage({t:'done',out:outs},tr)}catch(err){postMessage({t:'err',m:String(err&&err.message||err)})}};`;
let SGMWK=null;
function sgmWorker(){if(!SGMWK)SGMWK=new Worker(URL.createObjectURL(new Blob([SGMW],{type:'application/javascript'})));return SGMWK}
async function sgmSeparate(buf,kind,keep,prog,onCols){const M=await sgmPlan(kind),[L,R]=await neuTo44(buf),w=sgmWorker(),cw=onCols?(onCols.cw|0)||512:0;
  const out=await new Promise((res,rej)=>{SG2.neuRej=rej;w.onmessage=e=>{const d=e.data;if(d.t==='dl')prog('dl',d.p,d.mb);else if(d.t==='st')prog(d.m,0);else if(d.t==='p')prog('run',d.p);else if(d.t==='cols'){if(onCols)onCols(d)}else if(d.t==='err'){SG2.neuRej=null;rej(new Error(d.m))}else if(d.t==='done'){SG2.neuRej=null;res(d.out)}};
    w.onerror=e=>{SG2.neuRej=null;rej(new Error(e.message||'the separation worker failed'))};w.postMessage({base:SGM_ORT,url:M.url,ep:M.ep,M:M.M,L,R,keep,cores:navigator.hardwareConcurrency||4,cw},[L.buffer,R.buffer])});
  ensureCtx();const r=[];for(const O of out){if(!O){r.push(null);continue}const b=ctx.createBuffer(2,O[0].length,44100);b.copyToChannel(O[0],0);b.copyToChannel(O[1],1);r.push(b);await new Promise(q=>setTimeout(q,0))}return r}
/* listening before adding (Ilja 13 Dec 19:44: "you should be able to play each individual one"): one stem (or the mix) at a time through
   the preview bus; a click on a lane plays from there. No timer or loop: the playhead is one CSS transform transition. */
let SGM_PV=null;
function sgmStop(){const p=SGM_PV;SGM_PV=null;if(!p)return;try{p.s.onended=null;p.s.stop()}catch(e){}if(p.b){p.b.textContent='▶';p.b.classList.remove('on')}if(p.row)p.row.classList.remove('sgmOn');if(p.ph){p.ph.style.transition='none';p.ph.hidden=true}}
function sgmPlay(j,i,at,el){const same=SGM_PV&&SGM_PV.j===j&&SGM_PV.i===i&&at==null;sgmStop();if(same)return;const buf=i<0?j.src:j.bufs&&j.bufs[i];if(!buf||!el)return;
  ensureCtx();ctx.resume();const dur=buf.duration,t0=Math.max(0,Math.min(dur-.01,at||0)),s=ctx.createBufferSource();s.buffer=buf;s.connect(prevIn);s.start(0,t0);
  const row=el.querySelector(i<0?'.sgLn.mix':`.sgLn[data-s="${i}"]`),b=row&&row.querySelector('.sgmPb'),ph=el.querySelector('.sgmPh');
  SGM_PV={s,j,i,b,row,ph};s.onended=()=>{if(SGM_PV&&SGM_PV.s===s)sgmStop()};if(b){b.textContent='■';b.classList.add('on')}if(row)row.classList.add('sgmOn');
  if(ph){ph.hidden=false;ph.style.transition='none';ph.style.transform=`translateX(${t0/dur*100}%)`;void ph.offsetWidth;ph.style.transition=sgReduce()?'none':`transform ${dur-t0}s linear`;ph.style.transform=sgReduce()?`translateX(${t0/dur*100}%)`:'translateX(100%)'}}
function sgmListen(m,j){const el=m.querySelector('.sgL');if(!el||el.querySelector('.sgmPb'))return;if(!el.querySelector('.sgmPh')){const ph=document.createElement('div');ph.className='sgmPh';ph.hidden=true;el.querySelector('.sgOv').appendChild(ph)}
  el.querySelectorAll('.sgLn').forEach(r=>{const i=r.classList.contains('mix')?-1:+r.dataset.s,nm=r.querySelector('.sgNm'),b=document.createElement('button');b.className='sgmPb';b.textContent='▶';b.dataset.al='stem.lane.play';
    const who=i<0?'the original mix':j.stems[i].name;b.title='Listen to '+who+' (click a lane to play from there)';b.setAttribute('aria-label','Listen to '+who);b.onclick=e=>{e.stopPropagation();sgmPlay(j,i,null,el)};nm.prepend(b);
    const cv=r.querySelector('.sgCv');cv.classList.add('sgmSeek');cv.addEventListener('click',e=>{if(e.target.closest('input'))return;const rc=cv.getBoundingClientRect(),buf=i<0?j.src:j.bufs&&j.bufs[i];if(!buf)return;sgmPlay(j,i,(e.clientX-rc.left)/rc.width*buf.duration,el)})})}
