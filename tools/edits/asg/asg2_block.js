/* ===== task ASG2 (Ilja, 14 Dec 2026: sidechain for the Transient Shaper and the Resonance Suppressor) =====
   Both devices join lane K's keyed list (MXSCT, the Sidechain row, mxScSet, the cable menu, pdc of the key, export) through wrappers only.
   Rule: no key = exactly as before. Without f.p.sc the devices keep their own processors (al-trans, al-reson), untouched. With a key the
   worklet node is swapped for a keyed twin (as lane K swaps the Gate for al-mxgate) that differs in one place only:
   - al-asgtrans: the two level followers listen to the key (its Focus band through the same 24 dB crossovers) instead of the sound,
     so the key's hits shape this sound. Negative Attack = the bass's first milliseconds duck under each kick, its body stays.
   - al-asgreson: a bin is pulled down where the key's level pokes out of this sound's smoothed spectrum (key / smoothed input, the
     same threshold, curve, Max reduction, Attack, Release, range), so the sound makes room exactly at the key's partials
     (soothe2's sidechain style). The key is buffered and windowed like the input, so both stay aligned (2048 frames, fxLat).
   421Thalamus does the same from the same saved field (alengine 1.43, dev_md.h, dev_stft.h, scene_load.h). No timer, no loop,
   no canvas: the twins only run where a key is set. Off switch: UI.asgKeyX=false (the two types leave MXSCT at start-up). */
function asgKeyWL(){return '\n;('+(function(){
 if(typeof Trn==='function'&&typeof mdTrLr==='function'){class AsgTrnK extends Trn{
  process(I,O){const x=io(I,O);if(!x)return true;const[L,R,oL,oR,n]=x,Kq=I[1]&&I[1].length?I[1]:null,KL=Kq&&Kq[0],KR=Kq&&(Kq[1]||Kq[0]),p=this.p,sr=sampleRate,sp=Math.max(.2,+p.speed||1),sens=.5+(p.sens??50)/100,
    At=(+p.attack||0)/100,St=(+p.sustain||0)/100,Gt=dB(+p.out||0),Mt=Math.max(0,Math.min(1,(p.mix??100)/100)),ta=Math.max(.5,+p.atime||12)/sp,tr=Math.max(5,+p.rtime||140)/sp,
    fa=1-Math.exp(-1/(.0008*sr/sp)),fr=1-Math.exp(-1/(tr/7*.001*sr)),sa=1-Math.exp(-1/(ta*.001*sr)),sr2=1-Math.exp(-1/(tr*.001*sr)),gc=1-Math.exp(-1/(.0006*sr)),ks=1-Math.exp(-1/(.0015*sr)),
    bands=!!p.bands,fo=MDTR_FO[p.focus]||0,split=bands||fo>0,clip=!!p.clip,N=this.N,La=Math.min(N-1,Math.max(0,Math.round(Math.min(5,p.look==null?2:+p.look||0)*sr/1000))),
    T0=p.bl===false?0:1,T1=p.bm===false?0:1,T2=p.bh===false?0:1,X1=Math.max(30,Math.min(1200,+p.x1||150)),X2=Math.max(X1*1.5,Math.min(14000,+p.x2||2500));
   if(!this.u){this.u=1;this.a=At;this.su=St;this.go=Gt;this.m=Mt;this.w0=T0;this.w1=T1;this.w2=T2;this.f1=X1;this.f2=X2;this.C=null}
   if(!this.SK){this.SK=new Float64Array(48);this.KQ=new Float64Array(6)}
   if(split){const kb=1-Math.exp(-n/(.003*sr));let ch=!this.C;for(const[k,t]of[['f1',X1],['f2',X2]]){const v=this[k];if(v!==t){this[k]=Math.abs(t-v)<t*1e-4?t:v+(t-v)*kb;ch=true}}
    if(ch)this.C=[mdTrBq(this.f1,sr,0),mdTrBq(this.f1,sr,1),mdTrBq(this.f2,sr,0),mdTrBq(this.f2,sr,1)]}
   const D=this.D,Q=this.Q,SK=this.SK,KQ=this.KQ,C=this.C;let w=this.w,f=this.f,s=this.s,g=this.g,a=this.a,su=this.su,go=this.go,m=this.m,w0=this.w0,w1=this.w1,w2=this.w2,mg=this.mg,mx=this.mx,pf=this.pf,dm=this.dm;
   const ksp=(v,o,j)=>{const lo=mdTrLr(C[0],SK,o,v),hi=mdTrLr(C[1],SK,o+4,v);KQ[j]=mdTrLr(C[2],SK,o+16,lo)+mdTrLr(C[3],SK,o+20,lo);KQ[j+1]=mdTrLr(C[2],SK,o+8,hi);KQ[j+2]=mdTrLr(C[3],SK,o+12,hi)};
   for(let i=0;i<n;i++){a+=(At-a)*ks;su+=(St-su)*ks;go+=(Gt-go)*ks;m+=(Mt-m)*ks;w0+=(T0-w0)*ks;w1+=(T1-w1)*ks;w2+=(T2-w2)*ks;
    const xl=L[i],xr=R[i],o=w*8;D[o]=xl;D[o+1]=xr;
    if(split){this.sp3(xl,0,0);this.sp3(xr,24,3);D[o+2]=Q[0];D[o+3]=Q[1];D[o+4]=Q[2];D[o+5]=Q[3];D[o+6]=Q[4];D[o+7]=Q[5]}
    const kl=KL?KL[i]:0,kr=KR?KR[i]:0;let det;
    if(fo&&C){ksp(kl,0,0);ksp(kr,24,3);const u=KQ[fo-1],v=KQ[fo+2];det=Math.max(u<0?-u:u,v<0?-v:v)}else det=Math.max(Math.abs(kl),Math.abs(kr));
    f+=(det>f?fa:fr)*(det-f);s+=(det>s?sa:sr2)*(det-s);const ls=lg(s);let df=(lg(f)-ls)*sens,t=df>0?a*df*.9:su*(-df)*.5;if(f>pf)pf=f;if(df>dm)dm=df;const fl=(ls+80)/6;if(fl<1)t*=fl>0?fl:0;
    t=t>18?18:t<-18?-18:t;g+=(dB(t)-g)*gc;
    const r=(w>=La?w-La:w-La+N)*8;let dl,dr,yl,yr;
    if(bands){const g0=1+w0*(g-1),g1=1+w1*(g-1),g2=1+w2*(g-1);dl=D[r+2]+D[r+3]+D[r+4];dr=D[r+5]+D[r+6]+D[r+7];yl=D[r+2]*g0+D[r+3]*g1+D[r+4]*g2;yr=D[r+5]*g0+D[r+6]*g1+D[r+7]*g2}
    else{dl=D[r];dr=D[r+1];yl=dl*g;yr=dr*g}
    yl=(dl+(yl-dl)*m)*go;yr=(dr+(yr-dr)*m)*go;if(clip){yl=mdTrSc(yl);yr=mdTrSc(yr)}oL[i]=yl;oR[i]=yr;w=w+1===N?0:w+1;if(g<mg)mg=g;if(g>mx)mx=g}
   this.w=w;this.f=f;this.s=s;this.g=g;this.a=a;this.su=su;this.go=go;this.m=m;this.w0=w0;this.w1=w1;this.w2=w2;this.mg=mg;this.mx=mx;this.pf=pf;this.dm=dm;
   this.c+=n;if(this.c>=512){this.c=0;this.port.postMessage({f:this.f,s:this.s,g:this.g,lo:this.mg,hi:this.mx,pf:this.pf,dm:this.dm,key:1});this.mg=1;this.mx=1;this.pf=0;this.dm=-99}return true}}
  registerProcessor('al-asgtrans',AsgTrnK);dnGuard(AsgTrnK,false)}
 if(typeof Res==='function'){class AsgResK extends Res{
  initSt(){super.initSt();const N=this.N,h=N/2+1;this.kb=[new Float64Array(N),new Float64Array(N)];this.kre=new Float64Array(N);this.kim=new Float64Array(N);this.kmag=new Float64Array(h)}
  process(I,O){const x=io(I,O);if(!x)return true;const[L,R,oL,oR,n]=x,Kq=I[1]&&I[1].length?I[1]:null,KL=Kq&&Kq[0],KR=Kq&&(Kq[1]||Kq[0]),N=this.N,H=this.H,ins=[L,R],ks=[KL,KR],outs=[oL,oR],m=(this.p.mix??100)/100,g=1/(this.os*.375);
   for(let i=0;i<n;i++){for(let c=0;c<2;c++){const dry=this.inb[c][this.wp];this.inb[c][this.wp]=ins[c][i];this.kb[c][this.wp]=ks[c]?ks[c][i]:0;const ob=this.outb[c];outs[c][i]=dry*(1-m)+ob[this.wp]*g*m;ob[this.wp]=0}this.wp=(this.wp+1)%N;if(++this.cnt>=H){this.cnt=0;this.frames()}}return true}
  frames(){const N=this.N,h=N/2+1,kre=this.kre,kim=this.kim,km=this.kmag;for(let c=0;c<2;c++){const kb=this.kb[c];for(let i=0;i<N;i++){kre[i]=kb[(this.wp+i)%N]*this.win[i];kim[i]=0}this.fft(kre,kim,false);for(let k=0;k<h;k++)km[k]=Math.hypot(kre[k],kim[k]);
    for(let i=0;i<N;i++){this.re[i]=this.inb[c][(this.wp+i)%N]*this.win[i];this.im[i]=0}this.fft(this.re,this.im,false);this.proc(c);this.fft(this.re,this.im,true);const ob=this.outb[c];for(let i=0;i<N;i++)ob[(this.wp+i)%N]+=this.re[i]*this.win[i]}}
  proc(c){const N=this.N,h=N/2+1,p=this.p,re=this.re,im=this.im,mag=this.mag,sm=this.sm,km=this.kmag,gr=this.gr[c],fpb=sampleRate/N,depth=(p.depth??50)/100,sel=Math.max(.2,p.sel??1),shp=Math.max(1,p.sharp??8),lo=p.lo||80,hi=p.hi||12000,att=1-Math.exp(-this.H/sampleRate/Math.max(.001,(p.att||10)/1000)),rel=1-Math.exp(-this.H/sampleRate/Math.max(.001,(p.rel||120)/1000));
   for(let k=0;k<h;k++)mag[k]=Math.hypot(re[k],im[k]);const w=Math.max(2,Math.round(shp*(N/2048)*3));for(let k=0;k<h;k++){const a=Math.min(h-1,k+w),b=Math.max(0,k-w);let s=0;for(let j=b;j<=a;j+=Math.max(1,w>>2)){s+=mag[j]}sm[k]=s/Math.ceil((a-b+1)/Math.max(1,w>>2))+1e-9}
   for(let k=1;k<h-1;k++){const f=k*fpb;let t=1;if(f>=lo&&f<=hi){const ex=km[k]/sm[k];const over=Math.max(0,Math.log2(ex)-.35/sel);t=Math.pow(2,-over*depth*2.2*(p.mode==='soft'?.6:1))}
    const tg=Math.max(dB(-(p.max??18)),t),g0=gr[k];gr[k]=g0+(tg-g0)*(tg<g0?att:rel);re[k]*=gr[k];im[k]*=gr[k]}
   for(let k=1;k<N/2;k++){re[N-k]=re[k];im[N-k]=-im[k]}
   if(c===0&&++this.c%4===0){for(let i=0;i<96;i++){const f=20*Math.pow(1000,i/95),k=Math.min(h-1,Math.round(f/fpb));this.out[i]=gr[k]}this.port.postMessage({gr:this.out.slice(),m:sm.slice(0,0),key:1})}}}
  registerProcessor('al-asgreson',AsgResK);dnGuard(AsgResK,false)}
}).toString()+')();\n'}
const ASG_KEYT={trans:'al-asgtrans',reson:'al-asgreson'};
if(UI.asgKeyX!==false){
 if(typeof sndWL==='function'){const _w=sndWL;sndWL=function(){return _w()+asgKeyWL()}}
 MXSCT.trans='Transient Shaper';MXSCT.reson='Resonance Suppressor';
 const _ku=mxKeyUp,_kd=mxKeyDown;
 mxKeyUp=function(c,X,f){if(!(f&&ASG_KEYT[f.type]&&X&&X.mxO))return _ku.apply(this,arguments);if(X.mxK)return X.mxK;
  const key=c.createGain(),M={key,c,type:f.type,st:[],gr:[0,0,0,0,0],on:false,src:null,E:null,f,asg:1};X.mxK=M;
  mxWhen(c,()=>{if(X.mxK!==M||M.on||!X.node)return;try{const n0=X.node,G=new AudioWorkletNode(c,ASG_KEYT[f.type],{numberOfInputs:2,numberOfOutputs:1,outputChannelCount:[2],channelCount:2,channelCountMode:'explicit',processorOptions:{p:X.sp?X.sp(X.p):X.p}});
   G.port.onmessage=n0.port.onmessage;X.in.disconnect(n0);n0.disconnect(X.mxO);X.in.connect(G,0,0);key.connect(G,0,1);G.connect(X.mxO);M.n0=n0;X.node=G;M.on=true}catch(e){console.warn('AudioLab sidechain (ASG2)',e)}});
  return M};
 mxKeyDown=function(X,f){const M=X&&X.mxK;if(!(M&&M.asg))return _kd.apply(this,arguments);
  try{if(M.src){try{M.src.disconnect(M.E?M.E.g:M.key)}catch(e){}}if(M.E){try{M.E.d.disconnect()}catch(e){}}
   if(M.on){const G=X.node;try{X.in.disconnect(G)}catch(e){}G.disconnect();X.node=M.n0;X.in.connect(M.n0);M.n0.connect(X.mxO);X.set(X.p)}
   try{M.key.disconnect()}catch(e){}}catch(e){console.warn('AudioLab sidechain (ASG2)',e)}X.mxK=null}}
window.ASG2_HOOKS={types:ASG_KEYT,wl:asgKeyWL};
/* ===== end task ASG2 ===== */
