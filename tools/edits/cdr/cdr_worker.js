/* ---------- worker (own code, built from these functions; no page state) ---------- */
function cdrWFft(re,im,inv){const n=re.length,T=cdrWFft.T||(cdrWFft.T={});let tw=T[n];if(!tw){tw=new Float64Array(n);for(let k=0;k<n/2;k++){tw[2*k]=Math.cos(2*Math.PI*k/n);tw[2*k+1]=-Math.sin(2*Math.PI*k/n)}T[n]=tw}
  for(let i=1,j=0;i<n;i++){let b=n>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j){let t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t}}
  const sg=inv?-1:1;for(let len=2;len<=n;len<<=1){const h=len>>1,st=n/len;for(let i=0;i<n;i+=len)for(let k=0;k<h;k++){const wr=tw[2*k*st],wi=sg*tw[2*k*st+1],p=i+k,q=p+h,tr=re[q]*wr-im[q]*wi,ti=re[q]*wi+im[q]*wr;re[q]=re[p]-tr;im[q]=im[p]-ti;re[p]+=tr;im[p]+=ti}}
  if(inv)for(let i=0;i<n;i++){re[i]/=n;im[i]/=n}}
function cdrWWin(n){const T=cdrWWin.T||(cdrWWin.T={});let w=T[n];if(!w){w=new Float32Array(n);for(let i=0;i<n;i++)w[i]=.5-.5*Math.cos(2*Math.PI*i/n);T[n]=w}return w}
/* one STFT pass over samples s0..s1 (hop n/4, Hann in and out). Both channels ride in one complex FFT (left = real, right = imaginary);
   every change is a real gain per bin, the same for both channels (stereo stays linked). P = power per bin (channels summed).
   gainFn(f, pos, P, G) fills G and returns true; need(f) false = frame unchanged (no FFT, copied as is). */
function cdrWStft(chs,n,s0,s1,gainFn,need){const L=chs[0].length,hop=n>>2,h=n>>1,a=chs[0],b=chs[1]||null,w=cdrWWin(n);s0=Math.max(0,s0|0);s1=Math.min(L,s1|0);if(s1<=s0)return chs;
  const N=s1-s0,oa=new Float32Array(N),ob=b?new Float32Array(N):null,ws=new Float32Array(N),re=new Float64Array(n),im=new Float64Array(n),P=new Float32Array(h+1),G=new Float32Array(h+1);
  const f0=Math.floor((s0-n)/hop)+1,f1=Math.floor((s1-1)/hop);
  for(let f=f0;f<=f1;f++){const p=f*hop,i0=Math.max(0,s0-p),i1=Math.min(n,s1-p);
    if(need&&!need(f,p)){for(let i=i0;i<i1;i++){const q=p+i,o=q-s0,ww=w[i]*w[i];oa[o]+=a[q]*ww;if(b)ob[o]+=b[q]*ww;ws[o]+=ww}continue}
    for(let i=0;i<n;i++){const q=p+i;if(q<0||q>=L){re[i]=0;im[i]=0}else{re[i]=a[q]*w[i];im[i]=b?b[q]*w[i]:0}}
    cdrWFft(re,im,false);
    for(let k=0;k<=h;k++){const m=k?n-k:0;if(b){const xr=(re[k]+re[m])/2,xi=(im[k]-im[m])/2,yr=(im[k]+im[m])/2,yi=(re[m]-re[k])/2;P[k]=xr*xr+xi*xi+yr*yr+yi*yi}else P[k]=re[k]*re[k]+im[k]*im[k]}
    G.fill(1);if(gainFn(f,p,P,G)){for(let k=0;k<=h;k++){const g=G[k];re[k]*=g;im[k]*=g;if(k&&k<h){re[n-k]*=g;im[n-k]*=g}}}
    cdrWFft(re,im,true);for(let i=i0;i<i1;i++){const q=p+i,o=q-s0;oa[o]+=re[i]*w[i];if(b)ob[o]+=im[i]*w[i];ws[o]+=w[i]*w[i]}}
  for(let o=0;o<N;o++){const v=ws[o];if(v>1e-6){a[s0+o]=oa[o]/v;if(b)b[s0+o]=ob[o]/v}}return chs}
/* level of a frame's bins k0..k1 in dB full scale (a full-scale sine = 0 dB) */
function cdrWDb(P,k0,k1,n,ch){let s=0;for(let k=Math.max(1,k0);k<=k1;k++)s+=P[k];return 10*Math.log10(Math.max(1e-20,s*2/(n*n*.375*.5*ch)))}
/* 64 log points 20 Hz .. sr/2: a per-bin power profile <-> a small saved print (dB) */
function cdrWPts(sr){const o=[],a=Math.log(20),z=Math.log(sr/2);for(let i=0;i<64;i++)o.push(Math.exp(a+(z-a)*i/63));return o}
function cdrWToPrint(pb,n,sr){const F=cdrWPts(sr),o=[];for(let i=0;i<64;i++){const c=F[i]*n/sr,r=Math.max(.5,c*.06);let s=0,m=0;for(let k=Math.max(1,Math.floor(c-r));k<=Math.min(pb.length-1,Math.ceil(c+r));k++){s+=pb[k];m++}o.push(Math.round(10*Math.log10(Math.max(1e-20,m?s/m:pb[Math.min(pb.length-1,Math.round(c))]))*10)/10)}return o}
function cdrWFromPrint(pr,n,sr){const F=cdrWPts(sr),h=n>>1,o=new Float32Array(h+1),lf=F.map(Math.log);for(let k=0;k<=h;k++){const l=Math.log(Math.max(20,k*sr/n));let i=0;while(i<62&&lf[i+1]<l)i++;const u=Math.max(0,Math.min(1,(l-lf[i])/(lf[i+1]-lf[i])));o[k]=Math.pow(10,(pr[i]+(pr[i+1]-pr[i])*u)/10)}return o}
/* noise floor per bin: the 12th percentile of the frame powers (a sample of up to 1500 frames), times 7.8 = the mean of noise whose 12th percentile that is */
function cdrWFloor(chs,n,s0,s1){const hop=n>>1,h=n>>1,L=chs[0].length,a=chs[0],b=chs[1],w=cdrWWin(n),re=new Float64Array(n),im=new Float64Array(n);s0=Math.max(0,s0|0);s1=Math.min(L,s1|0);
  const F=Math.max(1,Math.floor((s1-s0-n)/hop)),step=Math.max(1,Math.ceil(F/1500)),K=Math.ceil(F/step),M=new Float32Array(K*(h+1));let r=0;
  for(let f=0;f<F;f+=step,r++){const p=s0+f*hop;for(let i=0;i<n;i++){const q=p+i;re[i]=q<L?a[q]*w[i]:0;im[i]=b&&q<L?b[q]*w[i]:0}cdrWFft(re,im,false);
    for(let k=0;k<=h;k++){const m=k?n-k:0;let v;if(b){const xr=(re[k]+re[m])/2,xi=(im[k]-im[m])/2,yr=(im[k]+im[m])/2,yi=(re[m]-re[k])/2;v=xr*xr+xi*xi+yr*yr+yi*yi}else v=re[k]*re[k]+im[k]*im[k];M[r*(h+1)+k]=v}}
  const o=new Float32Array(h+1),col=new Float32Array(r);for(let k=0;k<=h;k++){for(let j=0;j<r;j++)col[j]=M[j*(h+1)+k];col.sort();o[k]=col[Math.min(r-1,Math.floor(r*.12))]*7.8+1e-14}return o}
/* De-hum: peaking cuts at the mains frequency and its harmonics, run forward and backward (no phase shift) */
function cdrWHumF(x,sr){const g=f=>{let s1=0,s2=0;const c=2*Math.cos(2*Math.PI*f/sr),N=Math.min(x.length,sr*20);for(let i=0;i<N;i++){const s=x[i]+c*s1-s2;s2=s1;s1=s}return s1*s1+s2*s2-c*s1*s2};
  let e50=0,e60=0;for(let k=1;k<=3;k++){e50+=g(50*k);e60+=g(60*k)}return e60>e50?60:50}
function cdrWDehum(chs,sr,p){const mono=chs.length>1?chs[0].map((v,i)=>(v+chs[1][i])*.5):chs[0],f0=p.f||cdrWHumF(mono,sr),H=Math.max(1,Math.min(12,p.h|0)),db=-Math.abs(p.d||30)/2,Q=100/Math.max(2,p.w||12);
  for(let k=1;k<=H;k++){const f=f0*k;if(f>sr*.45)break;const A=Math.pow(10,db/40),w0=2*Math.PI*f/sr,al=Math.sin(w0)/(2*Q),c=Math.cos(w0),a0=1+al/A,b0=(1+al*A)/a0,b1=-2*c/a0,b2=(1-al*A)/a0,a1=-2*c/a0,a2=(1-al/A)/a0;
    for(const x of chs)for(const dir of[1,-1]){let x1=0,x2=0,y1=0,y2=0;const n=x.length;for(let j=0;j<n;j++){const i=dir>0?j:n-1-j,v=x[i],y=b0*v+b1*x1+b2*x2-a1*y1-a2*y2;x2=x1;x1=v;y2=y1;y1=y;x[i]=y}}}
  return f0}
/* De-click: short bursts in the second difference that stand far above their surroundings, filled by prediction from both sides */
function cdrWClicks(chs,sr,s,ml){const a=chs[0],b=chs[1],n=a.length,e=new Float32Array(n);for(let i=2;i<n;i++){const v=b?(a[i]+b[i])*.5:a[i],v1=b?(a[i-1]+b[i-1])*.5:a[i-1],v2=b?(a[i-2]+b[i-2])*.5:a[i-2];e[i]=Math.abs(v-2*v1+v2)}
  const W=Math.round(sr*.01),cs=new Float64Array(n+1);for(let i=0;i<n;i++)cs[i+1]=cs[i]+e[i];const k=25*Math.pow(4/25,Math.max(0,Math.min(100,s))/100),maxL=Math.max(4,Math.round(sr*(ml||4)/1000)),gap=Math.round(sr*.0005),pad=Math.max(3,Math.round(sr*.0003)),out=[];
  let i=2;while(i<n){const lo=Math.max(0,i-W),hi=Math.min(n,i+W),m=(cs[hi]-cs[lo])/(hi-lo);if(e[i]>k*m&&e[i]>2e-4){let j=i,last=i;while(j<n&&j-last<=gap){const lo2=Math.max(0,j-W),hi2=Math.min(n,j+W);if(e[j]>k*.5*(cs[hi2]-cs[lo2])/(hi2-lo2))last=j;j++}
      if(last-i<=maxL)out.push(Math.max(0,i-pad),Math.min(n,last+pad));i=last+gap+1}else i++}
  return out}
function cdrWLpc(x,p){const r=new Float64Array(p+1);for(let l=0;l<=p;l++){let s=0;for(let i=l;i<x.length;i++)s+=x[i]*x[i-l];r[l]=s}r[0]*=1.0001;if(r[0]<1e-12)return null;
  const a=new Float64Array(p+1),t=new Float64Array(p+1);a[0]=1;let E=r[0];for(let i=1;i<=p;i++){let k=-r[i];for(let j=1;j<i;j++)k-=a[j]*r[i-j];k/=E;t.set(a);for(let j=1;j<i;j++)a[j]=t[j]+k*t[i-j];a[i]=k;E*=1-k*k;if(E<=0)break}return a}
function cdrWFill(x,s0,s1){const p=24,C=Math.min(512,s0,x.length-s1);if(C<p*2){for(let i=s0;i<s1;i++)x[i]=x[s0-1]||0;return}const g=s1-s0,fw=new Float64Array(g),bw=new Float64Array(g);
  const A=cdrWLpc(x.subarray(s0-C,s0),p),B=cdrWLpc(Float32Array.from(x.subarray(s1,s1+C)).reverse(),p);if(!A||!B){for(let i=s0;i<s1;i++)x[i]=0;return}
  const h=new Float64Array(p+g);for(let i=0;i<p;i++)h[i]=x[s0-p+i];for(let i=0;i<g;i++){let v=0;for(let j=1;j<=p;j++)v-=A[j]*h[p+i-j];h[p+i]=v;fw[i]=v}
  for(let i=0;i<p;i++)h[i]=x[s1+p-1-i];for(let i=0;i<g;i++){let v=0;for(let j=1;j<=p;j++)v-=B[j]*h[p+i-j];h[p+i]=v;bw[g-1-i]=v}
  for(let i=0;i<g;i++){const u=(i+1)/(g+1);x[s0+i]=fw[i]*(1-u)+bw[i]*u}}
function cdrWDeclick(chs,sr,p){const L=cdrWClicks(chs,sr,p.s??55,p.ml||4);for(let i=0;i<L.length;i+=2)for(const x of chs)cdrWFill(x,L[i],L[i+1]);return L.length/2}
/* De-noise + De-reverb + De-ess share one STFT pass (n 2048) */
function cdrWSpecRepair(chs,sr,R){const n=2048,h=n>>1,hop=n>>2,ch=chs.length,L=chs[0].length,N=R.noise,V=R.verb,E=R.ess;
  let nz=null,fl=0,fac=1,smN=0,Gn=null;if(N){nz=N.np&&N.np.length===64?cdrWFromPrint(N.np,n,sr):cdrWFloor(chs,n,0,L);fl=Math.pow(10,-Math.abs(N.r??12)/20);fac=.5*Math.pow(16,(N.s??60)/100);smN=Math.min(.95,(N.sm??30)/100*.9);Gn=new Float32Array(h+1).fill(1)}
  let D=0,dec=0,amtV=0,flV=0,hist=null,Gv=null;if(V){D=Math.max(1,Math.round(.05*sr/hop));dec=Math.exp(-13.8*D*hop/(sr*Math.max(.1,V.t||1.2)));amtV=(V.a??50)/100*1.5;flV=Math.pow(10,-Math.abs(V.r??12)/20);hist=[];Gv=new Float32Array(h+1).fill(1)}
  let kf=0,red=0,thE=0,rE=0;if(E){kf=Math.round(Math.min(sr*.45,E.f||6000)*n/sr);thE=E.th??-30;rE=Math.abs(E.r??8)}
  const rel=Math.exp(-hop/(sr*.06));
  cdrWStft(chs,n,0,L,(f,pos,P,G)=>{
    if(N){for(let k=0;k<=h;k++){const v=P[k]>0?1-fac*nz[k]/P[k]:0,g=Math.max(fl,Math.sqrt(Math.max(0,v))),o=Gn[k],a=g>o?smN*.5:smN;Gn[k]=o*a+g*(1-a)}
      for(let k=0;k<=h;k++){const g=(Gn[Math.max(0,k-1)]+2*Gn[k]+Gn[Math.min(h,k+1)])/4;G[k]*=N.dl?1-g:g}}
    if(V){const Pe=Float32Array.from(P,(v,k)=>v*G[k]*G[k]);hist.push(Pe);const old=hist.length>D?hist.shift():null;if(old){for(let k=0;k<=h;k++){const rv=dec*old[k],v=Pe[k]>0?1-amtV*rv/Pe[k]:0,g=Math.max(flV,Math.sqrt(Math.max(0,v))),o=Gv[k],a=g>o?.3:.6;Gv[k]=o*a+g*(1-a);G[k]*=Gv[k]}}}
    if(E){let s=0;for(let k=kf;k<=h;k++)s+=P[k]*G[k]*G[k];const lv=10*Math.log10(Math.max(1e-20,s*2/(n*n*.375*.5*ch))),want=lv>thE?Math.min(rE,(lv-thE)*.6):0;red=want>red?want:red*rel+want*(1-rel);
      if(red>.05){const g=Math.pow(10,-red/20),k0=Math.max(1,Math.round(kf/1.41));for(let k=k0;k<=h;k++){const u=k>=kf?1:(k-k0)/Math.max(1,kf-k0);G[k]*=1-u*(1-g)}}}
    return true});return chs}
function cdrWRepair(chs,sr,R){const info={};if(R.click)info.clicks=cdrWDeclick(chs,sr,R.click);if(R.hum)info.hum=cdrWDehum(chs,sr,R.hum);if(R.noise||R.verb||R.ess)cdrWSpecRepair(chs,sr,R);return info}
/* spectral edits: shapes in samples x log2(Hz); a mask row per frame (soft edges), then Attenuate / Erase / Heal as gains */
function cdrWIv(E,s,sr){const o=[],l2=Math.log2;if(E.k==='box'){if(s>=E.s0&&s<=E.s1)o.push([l2(Math.max(1,E.f0)),l2(Math.max(2,E.f1))])}
  else if(E.k==='harm'){if(s>=E.s0&&s<=E.s1)for(let i=1;i<=E.n;i++){const c=l2(E.f*i);if(E.f*i>sr/2)break;o.push([c-E.w/12,c+E.w/12])}}
  else if(E.k==='lasso'){const P=E.pts,xs=[];for(let i=0;i<P.length;i++){const a=P[i],b=P[(i+1)%P.length];if((a[0]<=s&&b[0]>s)||(b[0]<=s&&a[0]>s)){const u=(s-a[0])/(b[0]-a[0]);xs.push(l2(Math.max(1,a[1]))+(l2(Math.max(1,b[1]))-l2(Math.max(1,a[1])))*u)}}xs.sort((x,y)=>x-y);for(let i=0;i+1<xs.length;i+=2)o.push([xs[i],xs[i+1]])}
  else if(E.k==='brush'){for(const p of E.pts){const d=(s-p[0])/E.rs;if(d*d>=1)continue;const r=E.rf*Math.sqrt(1-d*d),c=l2(Math.max(1,p[1]));o.push([c-r,c+r])}}return o}
function cdrWRow(E,s,n,sr,row){row.fill(0);const h=n>>1,lb=k=>Math.log2(Math.max(1,k*sr/n));for(const[a,z]of cdrWIv(E,s,sr)){const b0=Math.pow(2,a)*n/sr,b1=Math.pow(2,z)*n/sr,k0=Math.max(0,Math.floor(b0-1.5)),k1=Math.min(h,Math.ceil(b1+1.5));
    for(let k=k0;k<=k1;k++){const v=Math.max(0,Math.min(1,Math.min(k-b0,b1-k)/1.5+.5));if(v>row[k])row[k]=v}}return row}
function cdrWEdits(chs,sr,ed,n){const L=chs[0].length,hop=n>>2,h=n>>1;const E=ed.filter(e=>e.on!==false);if(!E.length)return chs;
  for(const e of E){const b=cdrWBox(e);e.F0=Math.floor((b[0]-n)/hop);e.F1=Math.ceil(b[1]/hop)}
  const lo=Math.max(0,Math.min(...E.map(e=>e.F0))*hop-n),hi=Math.min(L,(Math.max(...E.map(e=>e.F1))+1)*hop+2*n);
  /* Heal: the power just before and just after the shape, per bin */
  const ref=(p0)=>{const a=chs[0],b=chs[1],w=cdrWWin(n),re=new Float64Array(n),im=new Float64Array(n),o=new Float32Array(h+1);for(let j=0;j<2;j++){const p=p0+j*hop;for(let i=0;i<n;i++){const q=p+i;re[i]=q>=0&&q<L?a[q]*w[i]:0;im[i]=b&&q>=0&&q<L?b[q]*w[i]:0}cdrWFft(re,im,false);
      for(let k=0;k<=h;k++){const m=k?n-k:0;let v;if(b){const xr=(re[k]+re[m])/2,xi=(im[k]-im[m])/2,yr=(im[k]+im[m])/2,yi=(re[m]-re[k])/2;v=xr*xr+xi*xi+yr*yr+yi*yi}else v=re[k]*re[k]+im[k]*im[k];o[k]+=v/2}}return o};
  for(const e of E)if(e.op==='heal'){const b=cdrWBox(e);e.ra=ref(Math.round(b[0])-n-2*hop);e.rb=ref(Math.round(b[1])+hop)}
  const row=new Float32Array(h+1),r1=new Float32Array(h+1),r2=new Float32Array(h+1);
  cdrWStft(chs,n,lo,hi,(f,pos,P,G)=>{const sc=pos+n/2;let any=false;for(const e of E){if(f<e.F0||f>e.F1)continue;cdrWRow(e,sc,n,sr,row);cdrWRow(e,sc-hop,n,sr,r1);cdrWRow(e,sc+hop,n,sr,r2);
      let has=false;for(let k=0;k<=h;k++){row[k]=row[k]*.5+r1[k]*.25+r2[k]*.25;if(row[k]>0)has=true}if(!has)continue;any=true;
      if(e.op==='heal'){const b=cdrWBox(e),u=Math.max(0,Math.min(1,(sc-b[0])/Math.max(1,b[1]-b[0])));for(let k=0;k<=h;k++){const m=row[k];if(!m)continue;const T=e.ra[k]*(1-u)+e.rb[k]*u,Pe=P[k]*G[k]*G[k],g=Pe>1e-20?Math.min(4,Math.sqrt(T/Pe)):1;G[k]*=1-m*(1-g)}}
      else{const g=e.op==='erase'?.0003:Math.pow(10,-Math.abs(e.db??12)/20);for(let k=0;k<=h;k++){const m=row[k];if(m)G[k]*=1-m*(1-g)}}}
    return any},f=>E.some(e=>f>=e.F0&&f<=e.F1));return chs}
function cdrWBox(e){if(e.k==='box'||e.k==='harm')return[e.s0,e.s1];const xs=e.pts.map(p=>p[0]),r=e.k==='brush'?e.rs:0;return[Math.min(...xs)-r,Math.max(...xs)+r]}
/* analysis for the device pictures: level per log band over time, mean spectrum, noise floor, the low spectrum for hum */
function cdrWAn(chs,sr){const n=2048,h=n>>1,hop=n>>1,L=chs[0].length,a=chs[0],b=chs[1],ch=chs.length,w=cdrWWin(n),re=new Float64Array(n),im=new Float64Array(n),F=cdrWPts(sr),NB=64,COLS=240;
  const bk=new Int16Array(h+1);for(let k=0;k<=h;k++){const f=k*sr/n;let i=0;while(i<63&&F[i+1]<=f)i++;bk[k]=f<F[0]?-1:i}
  const frames=Math.max(1,Math.floor((L-n)/hop)+1),M=new Float32Array(COLS*NB),cnt=new Float32Array(COLS),mean=new Float64Array(h+1),allP=[];
  const step=Math.max(1,Math.floor(frames/2400));for(let f=0;f<frames;f+=step){const p=f*hop;for(let i=0;i<n;i++){const q=p+i;re[i]=q<L?a[q]*w[i]:0;im[i]=b&&q<L?b[q]*w[i]:0}cdrWFft(re,im,false);
    const col=Math.min(COLS-1,Math.floor(f/frames*COLS)),Pf=new Float32Array(h+1);cnt[col]++;
    for(let k=0;k<=h;k++){const m=k?n-k:0;let v;if(b){const xr=(re[k]+re[m])/2,xi=(im[k]-im[m])/2,yr=(im[k]+im[m])/2,yi=(re[m]-re[k])/2;v=xr*xr+xi*xi+yr*yr+yi*yi}else v=re[k]*re[k]+im[k]*im[k];Pf[k]=v;mean[k]+=v;if(bk[k]>=0)M[col*NB+bk[k]]+=v*2/(n*n*.375*.5*ch)}allP.push(Pf)}
  for(let c=0;c<COLS;c++)for(let i=0;i<NB;i++)M[c*NB+i]=10*Math.log10(Math.max(1e-12,M[c*NB+i]/Math.max(1,cnt[c])));
  const K=allP.length;for(let k=0;k<=h;k++)mean[k]/=K;const fl=new Float32Array(h+1),col=new Float32Array(K);for(let k=0;k<=h;k++){for(let j=0;j<K;j++)col[j]=allP[j][k];col.sort();fl[k]=col[Math.floor(K*.12)]*7.8+1e-14}
  /* low spectrum 0..1000 Hz from a long FFT */
  const n2=16384,w2=cdrWWin(n2),lo=new Float64Array(Math.ceil(1000*n2/sr)+1);let cL=0;for(let p=0;p+n2<=L&&cL<24;p+=Math.max(n2,Math.floor((L-n2)/24)),cL++){const r2=new Float64Array(n2),i2=new Float64Array(n2);for(let i=0;i<n2;i++){r2[i]=(b?(a[p+i]+b[p+i])*.5:a[p+i])*w2[i]}cdrWFft(r2,i2,false);for(let k=0;k<lo.length;k++)lo[k]+=r2[k]*r2[k]+i2[k]*i2[k]}
  const low=Float32Array.from(lo,v=>10*Math.log10(Math.max(1e-20,v/Math.max(1,cL)*4/(n2*n2*.375*.5))));
  const mono=b?a.map((v,i)=>(v+b[i])*.5):a;
  return{M,cols:COLS,nb:NB,pts:F,mean:cdrWToPrint(mean,n,sr),floor:cdrWToPrint(fl,n,sr),low,lowHz:sr/n2,hum:cdrWHumF(mono,sr),dur:L/sr}}
function cdrWLearn(chs,sr){const n=2048,h=n>>1,hop=n>>1,L=chs[0].length,a=chs[0],b=chs[1],w=cdrWWin(n),re=new Float64Array(n),im=new Float64Array(n),m=new Float64Array(h+1);let c=0;
  for(let p=0;p+n<=L||(p===0&&L>256);p+=hop){for(let i=0;i<n;i++){const q=p+i;re[i]=q<L?a[q]*w[i]:0;im[i]=b&&q<L?b[q]*w[i]:0}cdrWFft(re,im,false);c++;
    for(let k=0;k<=h;k++){const mm=k?n-k:0;if(b){const xr=(re[k]+re[mm])/2,xi=(im[k]-im[mm])/2,yr=(im[k]+im[mm])/2,yi=(re[mm]-re[k])/2;m[k]+=xr*xr+xi*xi+yr*yr+yi*yi}else m[k]+=re[k]*re[k]+im[k]*im[k]}if(p+n>L)break}
  for(let k=0;k<=h;k++)m[k]/=Math.max(1,c);return cdrWToPrint(m,n,sr)}
/* the spectrogram picture: W columns x H rows (log frequency fmin..fmax), 0..255 */
function cdrWSpec(chs,sr,n,W,H,fmin){const a=chs[0],b=chs[1],L=a.length,h=n>>1,w=cdrWWin(n),re=new Float64Array(n),im=new Float64Array(n),out=new Uint8Array(W*H),fmax=Math.min(20000,sr/2),P=new Float32Array(h+1),lr=Math.log(fmax/fmin);
  const rk=[];for(let y=0;y<=H;y++)rk.push(fmin*Math.exp(lr*y/H)*n/sr);const norm=n*n/16;
  for(let x=0;x<W;x++){const c=Math.round((x+.5)/W*L)-h;for(let i=0;i<n;i++){const q=c+i;re[i]=q>=0&&q<L?(b?(a[q]+b[q])*.5:a[q])*w[i]:0;im[i]=0}cdrWFft(re,im,false);for(let k=0;k<=h;k++)P[k]=re[k]*re[k]+im[k]*im[k];
    for(let y=0;y<H;y++){const k0=rk[y],k1=rk[y+1];let v;if(k1-k0<1){const k=Math.min(h-1,Math.floor((k0+k1)/2)),u=(k0+k1)/2-k;v=P[k]*(1-u)+P[k+1]*u}else{v=0;for(let k=Math.floor(k0);k<=Math.min(h,Math.ceil(k1));k++)if(P[k]>v)v=P[k]}
      const db=10*Math.log10(Math.max(1e-20,v/norm));out[(H-1-y)*W+x]=Math.max(0,Math.min(255,Math.round((db+96)/96*255)))}}return out}
function cdrWMain(){onmessage=e=>{const d=e.data;let out,info=null;try{
    if(d.op==='repair'){info=cdrWRepair(d.chs,d.sr,d.R);out=d.chs}else if(d.op==='edits'){const L=d.ed.map(x=>Object.assign({},x));out=cdrWEdits(d.chs,d.sr,L,d.n)}
    else if(d.op==='an'){postMessage({id:d.id,out:cdrWAn(d.chs,d.sr)});return}else if(d.op==='learn'){postMessage({id:d.id,out:cdrWLearn(d.chs,d.sr)});return}
    else if(d.op==='clicks'){postMessage({id:d.id,out:cdrWClicks(d.chs,d.sr,d.s,d.ml)});return}
    else if(d.op==='spec'){const o=cdrWSpec(d.chs,d.sr,d.n,d.W,d.H,d.fmin);postMessage({id:d.id,out:o},[o.buffer]);return}}
  catch(err){postMessage({id:d.id,err:String(err&&err.stack||err)});return}postMessage({id:d.id,out,info},out.map(o=>o.buffer))}}
