/* ---------- the DSP (runs in the worklet; the main thread and node can run it too). native/engine/core/dev_kstone.h is the same code,
   line for line: change both. ---------- */
function kstCore(){
  const TAU=6.283185307179586,LN10=2.302585092994046,HAD=0.35355339059327373;
  const num=(v,d)=>{v=+v;return v===v&&v!==Infinity&&v!==-Infinity?v:d},cl=(v,a,b)=>v<a?a:v>b?b:v;
  /* the eight tail lines (ms at Size 1/6), the four input diffusers, the eight early taps (ms) and their gains */
  const LMS=[37.1,41.9,47.3,53.9,61.1,67.7,73.9,83.3],APMS=[4.7,3.6,12.7,9.3],ERMS=[7.3,11.9,17.1,23.3,29.9,37.7,46.1,57.3],ERG=[0.62,-0.55,0.5,-0.44,0.39,-0.33,0.28,-0.22];
  /* radix-2 complex FFT in place (no scaling); inv: the inverse direction */
  function fftTab(n){const rev=new Int32Array(n),cs=new Float64Array(n>>1),sn=new Float64Array(n>>1);let b=0;while((1<<b)<n)b++;
    for(let i=0;i<n;i++){let r=0;for(let j=0;j<b;j++)if(i&(1<<j))r|=1<<(b-1-j);rev[i]=r}for(let i=0;i<(n>>1);i++){cs[i]=Math.cos(TAU*i/n);sn[i]=Math.sin(TAU*i/n)}return{n,rev,cs,sn}}
  function fft(T,re,im,inv){const n=T.n,rev=T.rev,cs=T.cs,sn=T.sn;
    for(let i=0;i<n;i++){const j=rev[i];if(j>i){let t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t}}
    for(let s=2;s<=n;s<<=1){const h=s>>1,st=n/s;for(let i=0;i<n;i+=s)for(let j=0;j<h;j++){const c=cs[j*st],w=inv?sn[j*st]:-sn[j*st],a=i+j,b=a+h,xr=re[b]*c-im[b]*w,xi=re[b]*w+im[b]*c;re[b]=re[a]-xr;im[b]=im[a]-xi;re[a]+=xr;im[a]+=xi}}}
  /* the wet signal's soft limit: straight up to 0.8, then a knee to 1.0 */
  function sclip(v){const a=v<0?-v:v;if(a<=0.8)return v;const s=0.8+0.2*Math.tanh((a-0.8)/0.2);return v<0?-s:s}
  class Engine{
    constructor(sr){this.sr=sr;const N=sr>60000?8192:4096,H=N>>2,K=(N>>1)+1;this.N=N;this.H=H;this.K=K;this.T=fftTab(N);
      this.win=new Float64Array(N);for(let i=0;i<N;i++)this.win[i]=0.5-0.5*Math.cos(TAU*i/N);
      this.bL=new Float64Array(N);this.bR=new Float64Array(N);this.yL=new Float64Array(N);this.yR=new Float64Array(N);this.yF=new Float64Array(N);this.pos=0;this.hc=0;
      this.re=new Float64Array(N);this.im=new Float64Array(N);this.fr=new Float64Array(N);this.fi=new Float64Array(N);
      this.G=new Float64Array(K).fill(1);this.A=new Float64Array(2*K);this.F=new Float64Array(2*K);this.ph=new Float64Array(2*K);
      this.p1=new Int32Array(K);this.p2=new Int32Array(K);this.d1=new Float64Array(K);this.mw=new Float64Array(K);this.lf=new Float64Array(K);this.bd=new Int32Array(K);
      const bin=sr/N;for(let k=0;k<K;k++){const f=k*bin;if(k<1||f<30){this.p1[k]=0;this.p2[k]=0;this.d1[k]=0;this.mw[k]=0;this.lf[k]=0;this.bd[k]=-1;continue}
        const m=69+12*Math.log2(f/440),r=Math.round(m);this.p1[k]=((r%12)+12)%12;this.p2[k]=(((m>r?r+1:r-1)%12)+12)%12;this.d1[k]=(m>r?m-r:r-m)*100;
        this.mw[k]=1200*Math.log2((f+bin)/f);this.lf[k]=cl(f*0.0594630943592953/bin-1,0,1);
        this.bd[k]=f<100||f>8000?-1:f<261.6255653005986?0:f<523.2511306011972?1:f<1046.5022612023945?2:3}
      const dm=Math.ceil(0.16*sr)+4;this.dm=dm;this.dl=new Float64Array(8*dm);this.dw=0;this.len=new Float64Array(8);this.lp=new Float64Array(8);this.g=new Float64Array(8);
      this.apn=new Int32Array(4);this.apw=new Int32Array(4);this.apo=new Int32Array(4);let ao=0;for(let i=0;i<4;i++){const n=Math.max(2,Math.round(APMS[i]*0.001*sr));this.apn[i]=n;this.apo[i]=ao;ao+=n}this.ap=new Float64Array(ao);
      const pn=Math.ceil(0.42*sr)+4;this.pn=pn;this.pL=new Float64Array(pn);this.pR=new Float64Array(pn);this.pw=0;this.er=new Int32Array(8);this.erS=new Float64Array(8);this.pds=0;this.eS=0;this.pA=1-Math.exp(-1/(0.05*sr));
      this.w=new Float64Array(12);this.C=new Float64Array(12);this.ce=new Float64Array(12);this.rep=new Float64Array(64);this.ke=new Float64Array(48);this.cu=new Float64Array(12);this.rs=0;
      this.s8=new Float64Array(8);this.m8=new Float64Array(8);this.tl=new Float64Array(2048);this.tn=0;this.ti=0;this.last=-1;this.seed=0x2545f491;
      this.hs=0;this.env=0;this.eA=1-Math.exp(-1/(0.005*sr));this.eR=1-Math.exp(-1/(0.3*sr));this.mixS=0;this.dgS=1;this.sm=1-Math.exp(-1/(0.02*sr));
      this.fzA=0;this.fzE=0;this.fzOn=false;this.q=0;this.zz=true;this.mi=0;this.mo=0;this.first=true;this.set({});this.first=true}
    set(p){const sr=this.sr;this.size=cl(num(p.size,55),0,100)/100;this.rt=cl(num(p.decay,4),0.3,60);this.preI=Math.round(cl(num(p.pdly,20),0,250)*0.001*sr);
      this.dA=1-Math.exp(-TAU*Math.min(cl(num(p.damp,7000),500,20000),sr*0.45)/sr);this.hA=1-Math.exp(-TAU*cl(num(p.lo,120),10,2000)/sr);
      this.early=cl(num(p.early,25),0,100)/100;this.str=cl(num(p.strength,80),0,100)/100;this.wd=cl(num(p.width,30),5,100);this.shim=cl(num(p.shimmer,0),0,100)/100;
      this.duck=cl(num(p.duck,0),0,100)/100;this.mix=cl(num(p.mix,35),0,100)/100;
      const tr=v=>v===true||v==='true'||v===1;this.fz=tr(p.freeze);this.hold=tr(p.hold);
      const s=String(p.src==null?'song':p.src);this.src=s==='chords'?2:s==='track'?3:s==='learn'?4:s==='scale'?1:0;this.kp=(num(p.kp,2741)|0)&4095;
      const tl=p.tl;this.tn=0;if(tl&&tl.length>=2){const n=Math.min(1024,tl.length>>1);for(let i=0;i<n;i++){this.tl[2*i]=num(tl[2*i],0);this.tl[2*i+1]=num(tl[2*i+1],0)}this.tn=n}this.ti=0;
      for(let j=0;j<8;j++)this.er[j]=Math.round(ERMS[j]*0.001*sr*(0.4+0.9*this.size));
      if(this.first){this.first=false;this.mixS=this.mix;this.pds=this.preI;this.eS=this.early;for(let j=0;j<8;j++)this.erS[j]=this.er[j];for(let i=0;i<8;i++)this.len[i]=LMS[i]*0.001*sr*(0.25+1.5*this.size)}}
    /* the pitch classes the tail keeps, for a hop whose output centre is at song beat b (on: the song is playing) */
    weights(b,on){const w=this.w;let m=-1;
      if(this.src===4){let mx=0;for(let i=0;i<12;i++)if(this.C[i]>mx)mx=this.C[i];if(mx>1e-12){for(let i=0;i<12;i++)w[i]=cl((this.C[i]/mx-0.2)/0.3,0,1);return}m=4095}
      else if(this.src>=2){let c=0;if(on&&this.tn>0){const T=this.tl,n=this.tn;let i=this.ti;if(i>=n)i=n-1;while(i+1<n&&b>=T[2*i+2])i++;while(i>0&&b<T[2*i])i--;this.ti=i;if(b>=T[2*i])c=T[2*i+1]|0}
        if(c>0){m=c;this.last=c}else m=this.hold&&this.last>0?this.last:this.kp}
      else m=this.kp;
      if(m===0)m=4095;for(let i=0;i<12;i++)w[i]=(m>>i)&1}
    rnd(){this.seed=(Math.imul(this.seed,1664525)+1013904223)>>>0;return this.seed/4294967296}
    hop(b,on){const N=this.N,K=this.K,re=this.re,im=this.im,fr=this.fr,fi=this.fi,win=this.win,pos=this.pos,G=this.G,A=this.A,F=this.F,ph=this.ph,w=this.w;
      for(let j=0;j<N;j++){const k=(pos+j)%N;re[j]=this.bL[k]*win[j];im[j]=this.bR[k]*win[j]}
      fft(this.T,re,im,false);
      /* learn: the pitch classes of what rings (before the mask), about 2.5 s memory */
      if(this.src===4&&!this.hold){const ce=this.ce;ce.fill(0);let tot=0;for(let k=1;k<K-1;k++){if(this.bd[k]<0)continue;const a=re[k],bb=im[k],c=re[N-k],d=im[N-k],xr=0.5*(a+c),xi=0.5*(bb-d),zr=0.5*(bb+d),zi=0.5*(c-a),e=(xr*xr+xi*xi+zr*zr+zi*zi)*this.lf[k];ce[this.p1[k]]+=e;tot+=e}
        const ld=Math.exp(-this.H/(this.sr*2.5));if(tot>1e-12)for(let i=0;i<12;i++)this.C[i]=this.C[i]*ld+(ce[i]/tot)*(1-ld)}
      this.weights(b,on);
      const fzOn=this.fz;if(fzOn&&!this.fzOn){for(let k=0;k<2*K;k++){F[k]=A[k];ph[k]=TAU*this.rnd()}this.fzE=0;for(let k=0;k<2*K;k++)this.fzE+=F[k]}
      /* pressed while nothing rang: it waits for the first sound and holds that */
      else if(fzOn&&this.fzE<1e-6){this.fzE=0;for(let k=0;k<2*K;k++){F[k]=A[k];this.fzE+=F[k]}}this.fzOn=fzOn;
      this.fzA+=((fzOn?1:0)-this.fzA)*0.25;if(!fzOn&&this.fzA<1e-3)this.fzA=0;const fa=this.fzA,sh=this.shim>0;
      const str=this.str,wd=this.wd,ke=this.ke,cu=this.cu;ke.fill(0);cu.fill(0);if(sh){fr.fill(0);fi.fill(0)}
      for(let k=0;k<K;k++){const k2=(N-k)&(N-1),a=re[k],bb=im[k],c=re[k2],d=im[k2];
        let xr=0.5*(a+c),xi=0.5*(bb-d),zr=0.5*(bb+d),zi=0.5*(c-a);if(k===0||k===K-1){xi=0;zi=0}
        /* the mask: kept near a note of the scale or chord (Width, at least one bin; fading to nothing over another half Width), the rest turned down by Strength */
        let t=1;if(this.lf[k]>0){const W=wd>this.mw[k]?wd:this.mw[k],V=W*0.5>15?W*0.5:15,d1=this.d1[k],d2=100-d1,f1=d1<=W?1:d1>=W+V?0:1-(d1-W)/V,f2=d2<=W?1:d2>=W+V?0:1-(d2-W)/V,k1=w[this.p1[k]]*f1,k2b=w[this.p2[k]]*f2,kp=k1>k2b?k1:k2b;t=1-str*this.lf[k]*(1-kp)}
        G[k]+=0.35*(t-G[k]);const g=G[k];
        const mL=Math.sqrt(xr*xr+xi*xi),mR=Math.sqrt(zr*zr+zi*zi);A[k]=0.75*A[k]+0.25*mL;A[K+k]=0.75*A[K+k]+0.25*mR;
        const bd=this.bd[k];if(bd>=0){cu[this.p1[k]]+=(mL*mL+mR*mR)*(1-g*g);ke[bd*12+this.p1[k]]+=(mL*mL+mR*mR)*g*g}
        xr*=g;xi*=g;zr*=g;zi*=g;
        /* Freeze: the held spectrum (before the mask, so a new chord recolours it) with turning phases */
        if(fa>0){const s1=0.6*(this.rnd()-0.5),s2=0.6*(this.rnd()-0.5);ph[k]+=1.5707963267948966*k+s1;ph[K+k]+=1.5707963267948966*k+s2;if(ph[k]>1e4)ph[k]-=TAU*Math.floor(ph[k]/TAU);if(ph[K+k]>1e4)ph[K+k]-=TAU*Math.floor(ph[K+k]/TAU);
          const aL=fa*F[k]*g,aR=fa*F[K+k]*g;xr+=aL*Math.cos(ph[k]);xi+=aL*Math.sin(ph[k]);zr+=aR*Math.cos(ph[K+k]);zi+=aR*Math.sin(ph[K+k])}
        /* Shimmer: each kept bin an octave up (twice the frequency, twice the phase), mono, back into the tail */
        if(sh&&k>0&&2*k<K-1){let sr2=0,si2=0;const l2=xr*xr+xi*xi,r2=zr*zr+zi*zi;if(l2>1e-24){const r=Math.sqrt(l2);sr2+=(xr*xr-xi*xi)/r;si2+=2*xr*xi/r}if(r2>1e-24){const r=Math.sqrt(r2);sr2+=(zr*zr-zi*zi)/r;si2+=2*zr*zi/r}
          fr[2*k]=0.5*sr2;fi[2*k]=0.5*si2;fr[N-2*k]=0.5*sr2;fi[N-2*k]=-0.5*si2}
        /* both channels back into one spectrum: left in the real part, right in the imaginary part */
        if(k===0||k===K-1){re[k]=xr;im[k]=zr}else{re[k]=xr-zi;im[k]=xi+zr;re[N-k]=xr+zi;im[N-k]=zr-xi}}
      fft(this.T,re,im,true);const sc=1/(N*1.5);
      for(let j=0;j<N;j++){const k=(pos+j)%N,ww=win[j]*sc;this.yL[k]+=re[j]*ww;this.yR[k]+=im[j]*ww}
      if(sh){fft(this.T,fr,fi,true);for(let j=0;j<N;j++){const k=(pos+j)%N;this.yF[k]+=fr[j]*win[j]*sc}}
      /* the report for the picture: the kept energy per octave band and note, what was turned down per note */
      const rep=this.rep,nz=2/N;let mb=0;for(let i=0;i<12;i++)if(w[i]>0.5)mb|=1<<i;rep[0]=mb;rep[1]=this.mi;rep[2]=this.mo;rep[3]=fa;
      for(let i=0;i<48;i++)rep[4+i]=Math.sqrt(ke[i])*nz;for(let i=0;i<12;i++)rep[52+i]=Math.sqrt(cu[i])*nz;this.mi=0;this.mo=0;this.rs++}
    /* one block; inR may equal inL (mono). beat: the song's beat at the block's first frame, bps: beats per frame, on: the song plays */
    block(inL,inR,oL,oR,n,beat,bps,on){const N=this.N,sr=this.sr;let pk=0;for(let i=0;i<n;i++){const a=inL[i]<0?-inL[i]:inL[i],b=inR[i]<0?-inR[i]:inR[i];if(a>pk)pk=a;if(b>pk)pk=b}
      if(pk===0&&!this.fz&&this.fzA===0&&this.q>N+this.preI+this.dm){if(!this.zz){this.zz=true;this.bL.fill(0);this.bR.fill(0);this.yL.fill(0);this.yR.fill(0);this.yF.fill(0);this.dl.fill(0);this.ap.fill(0);this.pL.fill(0);this.pR.fill(0);this.lp.fill(0);this.hs=0;this.env=0;this.A.fill(0)}
        for(let i=0;i<n;i++){oL[i]=0;oR[i]=0}this.mixS=this.mix;this.pds=this.preI;this.eS=this.early;for(let j=0;j<8;j++)this.erS[j]=this.er[j];return}
      this.zz=false;
      /* the tail lines follow Size over about 80 ms; their gains give Decay (RT60) */
      const sz=0.25+1.5*this.size,bs=1-Math.exp(-n/(0.08*sr));for(let i=0;i<8;i++){this.len[i]+=(LMS[i]*0.001*sr*sz-this.len[i])*bs;this.g[i]=Math.exp(-3*LN10*this.len[i]/(sr*this.rt))}
      const g0=this.g[0],inG=0.6*Math.sqrt(Math.sqrt(1-g0*g0)),fbG=this.shim*0.5,dm=this.dm,dl=this.dl,len=this.len,gg=this.g,lp=this.lp,dA=this.dA,hA=this.hA,ap=this.ap,
        pn=this.pn,pL=this.pL,pR=this.pR,er=this.er,erS=this.erS,preI=this.preI,pA=this.pA,early=this.early,duck=this.duck,eA=this.eA,eR=this.eR,sm=this.sm,mix=this.mix;
      let pds=this.pds,eS=this.eS,env=this.env,hs=this.hs,mixS=this.mixS,dgS=this.dgS,q=this.q,mo=this.mo,dw=this.dw,pw=this.pw;
      for(let i=0;i<n;i++){const xl=inL[i],xr=inR[i],ax=xl<0?-xl:xl,ay=xr<0?-xr:xr,a=ax>ay?ax:ay;env+=(a>env?eA:eR)*(a-env);
        /* pre-delay and early taps glide (50 ms) to new times: no click when Pre-delay or Size moves */
        pL[pw]=xl;pR[pw]=xr;pds+=pA*(preI-pds);eS+=sm*(early-eS);let rp=pw-pds;if(rp<0)rp+=pn;const i0=rp|0,f0=rp-i0,i1=i0+1>=pn?0:i0+1;
        let eL=0,eRr=0;if(eS>1e-6)for(let j=0;j<8;j++){erS[j]+=pA*(er[j]-erS[j]);let qq=rp-erS[j];if(qq<0)qq+=pn;const k0=qq|0,fk=qq-k0,k1=k0+1>=pn?0:k0+1,vL=pL[k0]+(pL[k1]-pL[k0])*fk,vR=pR[k0]+(pR[k1]-pR[k0])*fk;
          if(j&1){eL+=ERG[j]*vR;eRr+=ERG[j]*vL}else{eL+=ERG[j]*vL;eRr+=ERG[j]*vR}}else for(let j=0;j<8;j++)erS[j]=er[j];
        const mono=0.5*((pL[i0]+(pL[i1]-pL[i0])*f0)+(pR[i0]+(pR[i1]-pR[i0])*f0));hs+=hA*(mono-hs);let u=mono-hs;
        const fb=this.yF[this.pos];this.yF[this.pos]=0;if(fbG>0)u+=fbG*Math.tanh(fb);
        for(let j=0;j<4;j++){const o=this.apo[j],w=this.apw[j],d=ap[o+w],y=d-0.6*u;ap[o+w]=u+0.6*y;u=y;this.apw[j]=w+1>=this.apn[j]?0:w+1}
        const s=this.s8,M=this.m8;for(let j=0;j<8;j++){let rp=dw-len[j];while(rp<0)rp+=dm;const r0=rp|0,fr=rp-r0,r1=r0+1>=dm?0:r0+1,b=j*dm;s[j]=dl[b+r0]+(dl[b+r1]-dl[b+r0])*fr}
        const a0=s[0]+s[1],a1=s[0]-s[1],a2=s[2]+s[3],a3=s[2]-s[3],a4=s[4]+s[5],a5=s[4]-s[5],a6=s[6]+s[7],a7=s[6]-s[7],
          b0=a0+a2,b2=a0-a2,b1=a1+a3,b3=a1-a3,b4=a4+a6,b6=a4-a6,b5=a5+a7,b7=a5-a7;
        M[0]=(b0+b4)*HAD;M[1]=(b1+b5)*HAD;M[2]=(b2+b6)*HAD;M[3]=(b3+b7)*HAD;M[4]=(b0-b4)*HAD;M[5]=(b1-b5)*HAD;M[6]=(b2-b6)*HAD;M[7]=(b3-b7)*HAD;
        for(let j=0;j<8;j++){lp[j]+=dA*(M[j]-lp[j]);dl[j*dm+dw]=(j&1?-u:u)*inG+gg[j]*lp[j]}
        dw=dw+1>=dm?0:dw+1;pw=pw+1>=pn?0:pw+1;
        const tL=0.5*(s[0]+s[2]+s[4]+s[6]),tR=0.5*(s[1]+s[3]+s[5]+s[7]);
        const P=this.pos;this.bL[P]=tL;this.bR[P]=tR;const yl=this.yL[P],yr=this.yR[P];this.yL[P]=0;this.yR[P]=0;this.pos=P+1>=N?0:P+1;
        if(++this.hc>=this.H){this.hc=0;this.mo=mo;this.hop(beat+(i+N*0.5)*bps,on);mo=this.mo}
        const dg=1/(1+duck*12*env);dgS+=sm*(dg-dgS);mixS+=sm*(mix-mixS);
        const wl=sclip((yl+eS*eL)*dgS),wr=sclip((yr+eS*eRr)*dgS),l=xl+mixS*(wl-xl),r=xr+mixS*(wr-xr);oL[i]=l;oR[i]=r;
        const ol=l<0?-l:l,or=r<0?-r:r;if(ol>mo)mo=ol;if(or>mo)mo=or;
        const lv=(tL<0?-tL:tL)+(yl<0?-yl:yl)+(eL<0?-eL:eL)+a;q=lv>1e-7?0:q+1}
      for(let j=0;j<8;j++)if(lp[j]<1e-30&&lp[j]>-1e-30)lp[j]=0;if(hs<1e-30&&hs>-1e-30)hs=0;
      this.pds=pds;this.eS=eS;this.env=env<1e-30?0:env;this.hs=hs;this.mixS=mixS;this.dgS=dgS;this.q=q>1e9?1e9:q;this.mo=mo;this.dw=dw;this.pw=pw;if(pk>this.mi)this.mi=pk}}
  return{v:1,Engine,sclip}}
