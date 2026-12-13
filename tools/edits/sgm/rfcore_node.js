/* RoFormer / SCNet spectrogram-model runner core (task SGM). Plain functions, no globals besides those passed in,
   so the same text runs in the app's blob worker and in Node for tests. */
function rfFFT(n){/* radix-2 complex FFT tables for size n; returns fwd(re,im) in place */
 const lg=Math.log2(n)|0,rev=new Uint32Array(n),cs=new Float64Array(n/2),sn=new Float64Array(n/2);
 for(let i=0;i<n;i++){let r=0,x=i;for(let b=0;b<lg;b++){r=(r<<1)|(x&1);x>>=1}rev[i]=r}
 for(let i=0;i<n/2;i++){cs[i]=Math.cos(2*Math.PI*i/n);sn[i]=-Math.sin(2*Math.PI*i/n)}
 return(re,im)=>{for(let i=0;i<n;i++){const j=rev[i];if(j>i){let t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t}}
  for(let sz=2;sz<=n;sz<<=1){const h=sz>>1,st=n/sz;for(let s=0;s<n;s+=sz)for(let k=0;k<h;k++){const a=s+k,b=a+h,wr=cs[k*st],wi=sn[k*st],xr=re[b]*wr-im[b]*wi,xi=re[b]*wi+im[b]*wr;re[b]=re[a]-xr;im[b]=im[a]-xi;re[a]+=xr;im[a]+=xi}}}}
function rfSetup(M){/* M: {L (segment samples the graph takes), logical (chunk length before SCNet padding), nfft, hop, win:'hann'|'none', norm:bool} */
 const N=M.nfft,F=N/2+1,T=1+Math.floor(M.L/M.hop),w=new Float64Array(N);for(let i=0;i<N;i++)w[i]=M.win==='none'?1:.5-.5*Math.cos(2*Math.PI*i/N);
 const P=N>>1,PL=M.L+2*P,env=new Float64Array(PL);for(let t=0;t<T;t++)for(let i=0;i<N;i++)env[t*M.hop+i]+=w[i]*w[i];
 return{N,F,T,w,P,env,fft:rfFFT(N),re:new Float64Array(N),im:new Float64Array(N),pad:new Float64Array(PL),acc:new Float64Array(PL),sc:M.norm?1/Math.sqrt(N):1}}
/* x: Float32Array(L) one channel -> writes re/im into outR/outI at [off + f*T + t] */
function rfStft(S,x,L,outR,outI,off){const{N,F,T,w,P,pad,re,im,fft,sc}=S;
 for(let i=0;i<L+2*P;i++){let j=i-P;if(L>1){const p=2*(L-1);j=((j%p)+p)%p;if(j>=L)j=p-j}else j=0;pad[i]=x[j]}
 for(let t=0;t<T;t++){const b=t*S.hop0;for(let i=0;i<N;i++){re[i]=pad[b+i]*w[i];im[i]=0}fft(re,im);for(let f=0;f<F;f++){outR[off+f*T+t]=re[f]*sc;outI[off+f*T+t]=im[f]*sc}}}
/* inverse of one channel: spec at [off + f*T + t] -> y Float32Array(L) */
function rfIstft(S,R,I,off,L,y){const{N,F,T,w,P,re,im,fft,acc,env,sc}=S;acc.fill(0);
 for(let t=0;t<T;t++){for(let f=0;f<F;f++){re[f]=R[off+f*T+t]/sc;im[f]=-I[off+f*T+t]/sc}im[0]=0;im[F-1]=0;for(let f=1;f<N-F+1;f++){re[N-f]=re[f];im[N-f]=-im[f]}/* irfft ignores the imaginary part of the DC and Nyquist bins, as torch.istft does */
  fft(re,im);const b=t*S.hop0;for(let i=0;i<N;i++)acc[b+i]+=re[i]/N*w[i]}/* conj -> fft -> conj (real part) = ifft*N */
 for(let i=0;i<L;i++){const e=env[i+P];y[i]=e>1e-11?acc[i+P]/e:0}}
/* Separate a whole stereo track. sess.run must take {spec_real, spec_imag} [1,2,F,T] and give out_spec_* [1,S,2,F,T].
   Mirrors unblend's apply_model with shifts=0: chunks every floor(Lc*0.75), triangular weights, short last chunk widened around its centre.
   ns: number of graph stems; comp: the graph emits stem 0 only and 'rest' = mix - stem 0. keep[k]: which output stems to build.
   onChunk(i, nc, outs, wsum, fe) is called after each chunk (fe = samples final so far). Returns outs[k] = [L,R] Float32Array or null. */
async function rfSeparate(M,run,Lch,Rch,keep,onChunk,stopped){
 const S=rfSetup(M);S.hop0=M.hop;const total=Lch.length,Lc=M.logical||M.L,padS=M.L-Lc,ST=Math.floor(Lc*.75),nso=M.comp?2:M.ns,F=S.F,T=S.T;
 const wt=new Float32Array(Lc),half=Lc>>1,pk=Math.max(half,Lc-half);for(let i=0;i<Lc;i++)wt[i]=(i<half?i+1:Lc-i)/pk;
 const outs=[];for(let k=0;k<nso;k++)outs.push(keep[k]?[new Float32Array(total),new Float32Array(total)]:null);const ws=new Float32Array(total);
 const xr=new Float32Array(2*F*T),xi=new Float32Array(2*F*T),seg=[new Float32Array(M.L),new Float32Array(M.L)],y=new Float32Array(M.L);
 const starts=[];for(let s=0;s<total;s+=ST)starts.push(s);if(!starts.length)starts.push(0);
 for(let ci=0;ci<starts.length;ci++){if(stopped&&stopped())throw Object.assign(new Error('stopped'),{stopped:true});
  const s0=starts[ci],cl=Math.min(Lc,total-s0),d=Lc-cl,a0=s0-(d>>1);
  for(let c=0;c<2;c++){const X=c?Rch:Lch,G=seg[c];G.fill(0);for(let i=0;i<Lc;i++){const q=a0+i;G[i]=q>=0&&q<total?X[q]:0}rfStft(S,G,M.L,xr,xi,c*F*T)}
  const r=await run(xr,xi,F,T),OR=r[0],OI=r[1];
  for(let k=0;k<nso;k++){if(!outs[k])continue;
   for(let c=0;c<2;c++){let Y;if(M.comp&&k===1){rfIstft(S,OR,OI,c*F*T,M.L,y);const G=seg[c];for(let i=0;i<M.L;i++)y[i]=G[i]-y[i];Y=y}else{rfIstft(S,OR,OI,(k*2+c)*F*T,M.L,y);Y=y}
    const D=outs[k][c],o=d>>1;for(let i=0;i<cl;i++)D[s0+i]+=Y[o+i]*wt[i]}}
  for(let i=0;i<cl;i++)ws[s0+i]+=wt[i];
  if(onChunk)await onChunk(ci,starts.length,outs,ws,ci===starts.length-1?total:Math.min(total,starts[ci+1]||total),s0+cl)}
 for(const O of outs){if(!O)continue;for(const D of O)for(let i=0;i<total;i++)D[i]/=Math.max(ws[i],1e-8)}return outs}
if(typeof module!=='undefined')module.exports={rfFFT,rfSetup,rfStft,rfIstft,rfSeparate};
