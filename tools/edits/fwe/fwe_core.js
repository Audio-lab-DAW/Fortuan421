/* the core: native/instruments/fila.cpp and phy_kit.h line for line, in plain JavaScript (doubles as there, float buffers as
   there, the same random generator to the bit), so the web engine and 421Thalamus play the same samples. Runs in the audio
   thread (the function is turned into text, as the other worklet engines) and in node for tools/native-lab/fwe_check.py.
   The stiff string's all-pass table (fila.cpp aTable, a slow fit) is not made here: FWE_ATAB below is the table 421Thalamus
   makes, dumped by tools/native-lab/fwe_atab_dump.cpp, passed in as T. */
function fweCore(T){
 const kPi=Math.PI,kV=8,kBlk=32,kMd=32,kSy=6,kDrN=64,kLines=3+kSy,kIn=8192;
 const MS=0,MSt=1,MR=2,MJ=3,EMal=0,EPl=1,EBow=2,EBr=3,EAu=4;
 const MODELS=['String','Stiff string','Tube (reed)','Tube (jet)'],EXCS=['Mallet','Pluck','Bow','Breath','Audio'],SYSN=['Octaves','Fifths','Chord','Song key'],BODYN=['None','Guitar','Violin','Sitar bridge','Box'];
 const BODIES=[[],[[98,8,.8],[205,10,.7],[410,12,.5],[1100,14,.3]],[[280,14,.7],[450,12,.6],[530,14,.5],[700,16,.4],[1500,18,.25]],[[160,9,.5],[330,12,.5],[760,16,.4],[1800,20,.3]],[[180,8,.8],[330,9,.6],[570,10,.5]]],BODYCNT=[0,4,5,4,3];
 const PAR=[['loss',.05,60,4],['bright',0,100,60],['stiff',0,100,0],['len',.25,4,1],['nonlin',0,100,0],['symp',-90,0,-90],['hard',0,100,50],['bpres',0,100,50],['bspd',0,100,50],
  ['noise',-90,0,-90],['strike',0,100,23],['pick',0,100,20],['pwid',0,100,50],['voices',1,8,4],['glide',0,2000,0],['tune',-36,36,0],['fine',-100,100,0],['knote',0,127,60],['mix',0,100,100]];
 const PI={};for(const q of PAR)PI[q[0]]=q;
 const clampd=(v,lo,hi)=>v<lo?lo:(v>hi?hi:v),dbToGain=db=>Math.pow(10,db/20),gainToDb=g=>g>1e-10?20*Math.log10(g):-200;
 const lround=x=>x<0?-Math.round(-x):Math.round(x),fl=v=>(v+1e-25)-1e-25;
 const softLimit=(x,knee,ceil)=>{const a=Math.abs(x);if(a<=knee)return x;const room=ceil-knee,over=a-knee,y=knee+room*over/(over+room);return x<0||(x===0&&1/x<0)?-y:y};
 const ap1Phase=(a,w)=>-w+2*Math.atan(a*Math.sin(w)/(1+a*Math.cos(w))),ap1Delay=(a,w)=>-ap1Phase(a,w)/w,ap1Group=(a,w)=>(1-a*a)/(1+2*a*Math.cos(w)+a*a);
 const lp1Phase=(c,w)=>-Math.atan(c*Math.sin(w)/(1-c*Math.cos(w))),lp1Delay=(c,w)=>-lp1Phase(c,w)/w,lp1Group=(c,w)=>(c*Math.cos(w)-c*c)/(1-2*c*Math.cos(w)+c*c),lp1Mag=(c,w)=>(1-c)/Math.sqrt(1-2*c*Math.cos(w)+c*c);
 const ap1ForDelay=(d,w0)=>{let lo=-.45,hi=.6;for(let i=0;i<52;i++){const m=.5*(lo+hi);if(ap1Delay(m,w0)>d)lo=m;else hi=m}return .5*(lo+hi)};
 const fold01=x=>{x=x%2;if(x<0)x+=2;return x>1?2-x:x};
 const stkBow=(dv,P)=>{const s=Math.abs(dv*(5-4*P))+.75,s2=s*s;return Math.min(1,1/(s2*s2))},stkBowPress=p=>.1+.8*p/100,stkBowSpeed=p=>.05+.4*p/100;
 const noteOfName=s=>{if(!s)return-1;s=String(s);const base=[9,11,0,2,4,5,7];let c0=s[0];if(c0>='a'&&c0<='g')c0=c0.toUpperCase();
  if(!(c0>='A'&&c0<='G')){const v=s.trim()===''?NaN:Number(s);return Number.isFinite(v)&&/^[+-]?\d+$/.test(s.trim())?clampd(v,0,127):-1}
  let n=base[c0.charCodeAt(0)-65],i=1;if(s[i]==='#'){n++;i++}else if(s[i]==='b'){n--;i++}const m=/^[+-]?\d+/.exec(s.slice(i));if(!m)return-1;return clampd(n+(parseInt(m[0],10)+2)*12,0,127)};
 /* xorshift64* in two 32-bit halves: the same numbers as phy::Rng */
 class Rng{constructor(){this.hi=0x9E3779B9;this.lo=0x7F4A7C15}
  seed(h,l){if(!h&&!l){h=0x9E3779B9;l=0x7F4A7C15}this.hi=h>>>0;this.lo=l>>>0}
  uni(){let h=this.hi,l=this.lo;
   l=(l^((l>>>12)|(h<<20)))>>>0;h=(h^(h>>>12))>>>0;
   h=(h^((h<<25)|(l>>>7)))>>>0;l=(l^(l<<25))>>>0;
   l=(l^((l>>>27)|(h<<5)))>>>0;h=(h^(h>>>27))>>>0;
   this.hi=h;this.lo=l;
   /* the low 64 bits of s x 2685821657736338717 (0x2545F4914F6CDD1D) */
   const KH=0x2545F491,KL=0x4F6CDD1D,a0=l&0xffff,a1=l>>>16,b0=KL&0xffff,b1=KL>>>16,p00=a0*b0,mid=a0*b1+a1*b0,p11=a1*b1;
   const low=p00+(mid%65536)*65536,lo32=low%4294967296,car=Math.floor(low/4294967296);
   const hi32=(p11+Math.floor(mid/65536)+car+Math.imul(h,KL)+Math.imul(l,KH))>>>0;
   return(hi32*2097152+Math.floor(lo32/2048))*(1/9007199254740992)}
  gauss(){let u=this.uni();if(u<1e-300)u=1e-300;return Math.sqrt(-2*Math.log(u))*Math.cos(2*kPi*this.uni())}}
 class Mallet{constructor(){this.W=0;this.k=0;this.norm=0;this.amp=0}
  start(hard,vel,fs){this.W=Math.max(2,lround(8e-3*Math.pow(.02,hard/100)*fs));let e2=0;for(let i=0;i<this.W;i++){const e=1-Math.cos(2*kPi*i/this.W);e2+=e*e}this.norm=1/Math.sqrt(e2);this.amp=vel;this.k=0}
  tick(){if(this.k>=this.W)return 0;const e=(1-Math.cos(2*kPi*this.k/this.W))*this.norm*this.amp;this.k++;return e}
  done(){return this.k>=this.W}}
 class PluckBurst{constructor(){this.b=new Float32Array(1024);this.e=new Float64Array(1024);this.n=0;this.k=0}
  start(hard,vel,fs,rng){this.n=Math.min(1024,Math.trunc(fs*.003));this.k=0;const e=this.e,n=this.n;let e2=0,z=0;const a=1-Math.exp(-2*kPi*1500*Math.pow(8,hard/100)/fs);
   for(let i=0;i<n;i++){const h=n>1?.5-.5*Math.cos(2*kPi*i/(n-1)):1;z+=a*(rng.gauss()*h-z);e[i]=z;e2+=z*z}const g=vel/(Math.sqrt(e2)+1e-9);for(let i=0;i<n;i++)this.b[i]=e[i]*g}
  tick(){return this.k<this.n?this.b[this.k++]:0}
  done(){return this.k>=this.n}}
 /* the stiff string's loop design */
 const stiffB=s=>.003*(s/100)*(s/100),loopC=b=>.85*(1-b/100);
 const loopPhase=(w,eta,c,a,M)=>-ap1Phase(eta,w)-lp1Phase(c,w)-(M?M*ap1Phase(a,w):0),loopGroup=(w,eta,c,a,M)=>ap1Group(eta,w)+lp1Group(c,w)+(M?M*ap1Group(a,w):0);
 function resonance(n,guess,Dint,eta,c,a,M){let w=Math.min(guess,.999*kPi);
  for(let it=0;it<30;it++){const f=w*Dint+loopPhase(w,eta,c,a,M)-2*kPi*n,d=Dint+loopGroup(w,eta,c,a,M);let nw=w-f/Math.max(d,1e-3);nw=clampd(nw,.5*w,Math.min(1.5*w,.9999*kPi));if(Math.abs(nw-w)<1e-13){w=nw;break}w=nw}return w}
 function tuneLoop(w0,c,a,M){const Dreq=2*kPi/w0-lp1Delay(c,w0)-(M?M*ap1Delay(a,w0):0),Di=Math.floor(Dreq-.5);return{Dint:Di,eta:ap1ForDelay(Dreq-Di,w0)}}
 const kTS=11,kTF=19,kTC=5,kTF0=20/48000;
 function aLookup(s,fn,c){if(!T)return 0;const si=clampd(s/10,0,kTS-1.0001),fj=clampd(2*Math.log2(Math.max(fn,kTF0)/kTF0),0,kTF-1.0001),ck=clampd(c/.85*(kTC-1),0,kTC-1.0001);
  const i=Math.trunc(si),j=Math.trunc(fj),k=Math.trunc(ck),u=si-i,v=fj-j,x=ck-k;let r=0;
  for(let di=0;di<2;di++)for(let dj=0;dj<2;dj++)for(let dk=0;dk<2;dk++)r+=(di?u:1-u)*(dj?v:1-v)*(dk?x:1-x)*T[((i+di)*kTF+(j+dj))*kTC+(k+dk)];return r}
 class Voice{constructor(){this.on=false;this.held=false;this.note=60;this.born=0;this.vel=1;this.f0=261.6;this.fGo=261.6;this.fNow=261.6;this.fade=0;this.fadeN=1;
   this.Dint=100;this.nb=50;this.nn=50;this.Dl=1;this.Dr=1;this.M=0;this.c=0;this.g=0;this.eta=0;this.a=0;this.tDi=10;this.tFr=0;this.rend=.99;
   this.lpz=0;this.apx=0;this.apy=0;this.dx=new Float64Array(kMd);this.dy=new Float64Array(kMd);this.en=0;this.shiftC=0;this.bAtt=0;this.bRel=1;this.w=0;this.nsy=0;
   this.sy=[];for(let k=0;k<kSy;k++)this.sy.push({D:0,eta:0,g:0,lp:0,ax:0,ay:0,lvl:0});this.blkPeak=0;this.pkDec=.5;this.mal=new Mallet();this.plk=new PluckBurst()}
  clear(){const n=new Voice();for(const k in n)if(k!=='dx'&&k!=='dy'&&k!=='sy'&&k!=='mal'&&k!=='plk')this[k]=n[k];this.dx.fill(0);this.dy.fill(0);for(const s of this.sy){s.D=0;s.eta=0;s.g=0;s.lp=0;s.ax=0;s.ay=0;s.lvl=0}
   this.mal=new Mallet();this.plk.n=this.plk.k=0}}
 class Engine{
  constructor(sr){this.sr=sr;this.vals={};for(const q of PAR)this.vals[q[0]]=q[3];this.drV=new Float32Array(kDrN);this.drSeq=0;this.drBlk=0;
   this.modelA=MS;this.excA=EPl;this.sysA=1;this.bodyA=0;this.ksrcA=0;this.effA=false;this.dirty=true;this.model=MS;this.exc=EPl;this.sys=1;this.body=0;this.eff=false;
   this.loss=4;this.bright=60;this.stiff=0;this.len=1;this.nonlin=0;this.symp=-90;this.hard=50;this.bpres=50;this.bspd=50;this.noise=-90;this.strike=23;this.pick=20;this.pwid=50;this.glideMs=0;this.tune=0;this.fine=0;this.mix=1;this.knote=60;
   this.bb0=new Float64Array(5);this.bb2=new Float64Array(5);this.ba1=new Float64Array(5);this.ba2=new Float64Array(5);this.bg=new Float64Array(5);this.bz=new Float64Array(20);
   this.sg=0;this.ng=0;this.ea=0;this.dcL=0;this.dcR=0;this.prePeak=0;this.outLvl=0;this.rng=new Rng();this.count=0;this.blk=0;this.inBuf=new Float32Array(kIn);this.inW=0;this.inR=0;this.effHeld=-1;this.pm=1;this.pmUsed=1;
   this.v=[];for(let k=0;k<kV;k++)this.v.push(new Voice());
   /* prepare(): every line holds one period of the lowest note (16 Hz) plus room */
   const need=Math.trunc(sr/16)+64;let n=1024;while(n<need)n<<=1;this.lineN=n;this.mask=n-1;this.mem=new Float64Array(n*kLines*kV);
   this.reset()}
  /* the control side: numbers clamped to the knob, the rest as fila.cpp setText / setExtra */
  setNum(k,v){const q=PI[k];if(q){this.vals[k]=Math.max(q[1],Math.min(q[2],v));this.dirty=true;return}this.setExtra(k,v)}
  setExtra(k,v){const i=Number.isFinite(v)?Math.floor(v):0;
   if(k==='body')this.modelA=clampd(i,0,3);else if(k==='exc')this.excA=clampd(i,0,4);else if(k==='syset')this.sysA=clampd(i,0,3);else if(k==='bodyr')this.bodyA=clampd(i,0,4);
   else if(k==='mode')this.effA=i===1;else if(k==='ksrc')this.ksrcA=clampd(i,0,2);this.dirty=true}
  setText(k,v){if(k==='body'){const i=MODELS.indexOf(v);if(i>=0)this.modelA=i}else if(k==='exc'){const i=EXCS.indexOf(v);if(i>=0)this.excA=i}else if(k==='syset'){const i=SYSN.indexOf(v);if(i>=0)this.sysA=i}
   else if(k==='bodyr'){const i=BODYN.indexOf(v);if(i>=0)this.bodyA=i}else if(k==='len'){if(v==='Real')this.setNum('len',1);else{const x=parseFloat(v);if(Number.isFinite(x))this.setNum('len',x)}}
   else if(k==='mode')this.effA=v==='Effect';else if(k==='ksrc')this.ksrcA=v==='Song key'?1:v==='MIDI track'?2:0;else if(k==='knote'){const n=noteOfName(v);if(n>=0)this.setNum('knote',n)}
   this.dirty=true}
  set(o){if(!o)return;for(const k in o){const v=o[k];if(typeof v==='number')this.setNum(k,v);else if(typeof v==='boolean')this.setNum(k,v?1:0);else if(typeof v==='string')this.setText(k,v)}this.dirty=true}
  p(k){return this.vals[k]}
  wantsInput(){return this.effA||this.excA===EAu}
  reset(){for(let k=0;k<kV;k++){this.v[k].clear();this.clearLines(k)}this.bz.fill(0);this.dcL=this.dcR=0;this.rng.seed(0,0xF11A0421);this.count=0;this.blk=0;this.dirty=true;
   this.inW=this.inR=0;this.effHeld=-1;this.prePeak=0;this.pm=this.pmUsed=1}
  line(vi,k){return(vi*kLines+k)*this.lineN}
  clearLines(vi){this.mem.fill(0,this.line(vi,0),this.line(vi,0)+this.lineN*kLines);this.v[vi].w=0}
  clearTail(vi){const v=this.v[vi];let need=Math.trunc((this.tube()?v.tDi:v.Dint)*5/4)+16;for(let k=0;k<v.nsy;k++)need=Math.max(need,v.sy[k].D+8);need=Math.min(need,this.lineN);
   for(let k=0;k<kLines;k++){const o=this.line(vi,k);this.mem.fill(0,o+this.lineN-need,o+this.lineN)}v.w=0}
  readAll(){const sr=this.sr;this.model=this.modelA;this.exc=this.excA;this.sys=this.sysA;this.body=this.bodyA;this.eff=this.effA;
   this.loss=this.p('loss');this.bright=this.p('bright');this.stiff=this.p('stiff');this.len=this.p('len');this.nonlin=this.p('nonlin');this.symp=this.p('symp');
   this.hard=this.p('hard');this.bpres=this.p('bpres');this.bspd=this.p('bspd');this.noise=this.p('noise');this.strike=this.p('strike');this.pick=this.p('pick');
   this.pwid=this.p('pwid');this.sg=dbToGain(this.symp);this.ng=this.noise>-89?dbToGain(this.noise):0;this.ea=1-Math.exp(-1/(.03*sr));this.glideMs=this.p('glide');this.tune=this.p('tune');this.fine=this.p('fine');this.mix=this.p('mix')/100;this.knote=lround(this.p('knote'));
   for(let k=0;k<BODYCNT[this.body];k++){const b=BODIES[this.body][k],w=2*kPi*Math.min(b[0],.45*sr)/sr,al=Math.sin(w)/(2*b[1]),a0=1+al;
    this.bb0[k]=al/a0;this.bb2[k]=-al/a0;this.ba1[k]=-2*Math.cos(w)/a0;this.ba2[k]=(1-al)/a0;this.bg[k]=2*b[2]}}
  tube(){return this.model===MR||this.model===MJ}
  noteHz(note){return 440*Math.pow(2,(note-69+this.tune+this.fine/100)/12)}
  design(v){const sr=this.sr,f=clampd(v.fNow*this.pm,16,sr/8),w0=2*kPi*f/sr;
   if(this.tube()){const D=this.model===MR?sr/f/2-1.5+1.1:sr/f-1.5+1.15;v.tDi=Math.max(1,Math.floor(D));v.tFr=D-v.tDi;if(v.tDi>this.lineN-4)v.tDi=this.lineN-4;
    v.pkDec=Math.pow(.1,kBlk/(2*v.tDi+kBlk));v.c=.6*(1-this.bright/100)+.05;v.rend=Math.min(.995,Math.pow(10,-3/(this.loss*f*2)));return}
   v.c=loopC(this.bright);v.M=(this.model===MSt&&this.stiff>0)?kMd:0;v.a=v.M?aLookup(this.stiff,f/sr,v.c):0;
   const t=tuneLoop(w0,v.c,v.a,v.M);v.Dint=Math.max(4,Math.min(t.Dint,this.lineN-64));v.eta=t.eta;
   v.g=Math.min(1,Math.pow(10,-3/(this.loss*f))/lp1Mag(v.c,w0));v.pkDec=Math.pow(.1,kBlk/(v.Dint+kBlk));
   const s=clampd(fold01(this.strike/100*this.len),.02,.98);v.nb=Math.max(2,lround(v.Dint*(1-s)));v.nn=Math.max(2,v.Dint-v.nb);
   const wd=.4*this.pwid/100,pk=this.pick/100;
   v.Dl=Math.max(1,lround(clampd(fold01(Math.max(pk-wd/2,0)*this.len),.02,.98)*v.Dint));v.Dr=Math.max(1,lround(clampd(fold01(Math.max(pk+wd/2,0)*this.len),.02,.98)*v.Dint))}
  designSym(v){v.nsy=0;if(this.tube()||this.symp<=-89)return;const sr=this.sr,f0=v.f0,fr=[0,0,0,0,0,0];
   if(this.sys===0){const x=[2,.5,4,.25,8,1.0007];for(let k=0;k<kSy;k++)fr[k]=f0*x[k]}
   else if(this.sys===1){const x=[1.5,3,.75,2,4.5,6];for(let k=0;k<kSy;k++)fr[k]=f0*x[k]}
   else if(this.sys===2){const x=[1.25,1.5,2,2.5,3,4];for(let k=0;k<kSy;k++)fr[k]=f0*x[k]}
   else{const r=f0,b=[r,r*Math.pow(2,4/12),r*Math.pow(2,7/12)];for(let k=0;k<3;k++){fr[k]=b[k]*Math.pow(2,Math.ceil(Math.log2(f0/b[k])));fr[k+3]=2*fr[k]}}
   const c=.2;for(let k=0;k<kSy;k++){const f=fr[k];if(!(f>0&&f<.4*sr))continue;const w0=2*kPi*f/sr,req=sr/f-lp1Delay(c,w0),D=Math.floor(req-.5);if(D<2||D>this.lineN-4)continue;
    const s=v.sy[v.nsy++];s.D=D;s.eta=ap1ForDelay(req-D,w0);s.g=Math.min(1,Math.pow(10,-3/(8*f))/lp1Mag(c,w0));s.lp=s.ax=s.ay=0;s.lvl=0}}
  start(vi,note,vel,from){const v=this.v[vi];v.on=true;v.held=true;v.note=note;v.vel=vel;v.born=this.count;v.fade=0;
   v.f0=this.noteHz(note);v.fGo=v.f0;v.fNow=(this.glideMs>0&&from>0)?from:v.f0;v.lpz=v.apx=v.apy=v.en=0;v.dx.fill(0);v.dy.fill(0);v.bAtt=0;v.bRel=1;v.blkPeak=1;
   this.design(v);this.designSym(v);if(v.fNow!==v.f0||this.eff)this.clearLines(vi);else this.clearTail(vi);
   v.mal.k=v.mal.W=0;v.plk.n=v.plk.k=0;if(!this.tube()&&!this.eff){if(this.exc===EMal)v.mal.start(this.hard,vel,this.sr);else if(this.exc===EPl)v.plk.start(this.hard,vel,this.sr,this.rng)}}
  effNote(pitch){this.effHeld=pitch;const v=this.v[0];if(!v.on){this.start(0,pitch,1,-1);return}v.note=pitch;v.f0=v.fGo=this.noteHz(pitch);if(this.glideMs<=0){v.fNow=v.f0;this.design(v)}}
  noteOn(pitch,vel){if(!(vel>0)){this.noteOff(pitch);return}this.update();if(this.eff){this.effNote(pitch);return}
   const poly=lround(clampd(this.p('voices'),1,8)),V=this.v;let live=0,slot=-1,from=-1,nbn=-1;
   for(const v of V)if(v.on&&v.fade===0)live++;for(const v of V)if(v.on&&v.born>nbn){nbn=v.born;from=v.fNow}
   if(live>=poly){let old=null;for(const v of V)if(v.on&&v.fade===0&&(!old||v.born<old.born))old=v;if(old)old.fade=old.fadeN=Math.max(1,Math.trunc(.003*this.sr))}
   for(let k=0;k<kV;k++)if(!V[k].on){slot=k;break}
   if(slot<0)for(let k=0;k<kV;k++){const v=V[k];if(slot<0||(v.fade>0&&(V[slot].fade===0||v.fade<V[slot].fade)))slot=k}
   this.start(slot,pitch,vel,from)}
  noteOff(pitch){for(const v of this.v)if(v.on&&v.held&&v.note===pitch)v.held=false;if(this.eff&&pitch===this.effHeld)this.effHeld=-1}
  allOff(){for(const v of this.v)if(v.on){v.held=false;v.fade=v.fadeN=Math.max(1,Math.trunc(.003*this.sr))}}
  input(x,n){for(let i=0;i<n;i++){this.inBuf[this.inW&(kIn-1)]=x[i];this.inW++}}
  update(){if(!this.dirty)return;this.dirty=false;const oModel=this.model,oSys=this.sys,oBody=this.body,oEff=this.eff,oSymp=this.symp;this.readAll();
   for(const v of this.v)if(v.on){if(this.model!==oModel){v.on=false;continue}this.design(v);if(this.sys!==oSys||(oSymp<=-89)!==(this.symp<=-89))this.designSym(v)}
   if(this.eff!==oEff)for(const v of this.v)v.on=false;if(this.body!==oBody)this.bz.fill(0)}
  blockStart(){this.update();if(this.eff&&!this.v[0].on)this.start(0,this.knote,1,-1);this.pm=1;
   const gk=this.glideMs>0?1-Math.exp(-kBlk/(this.glideMs*1e-3*this.sr/3)):1;
   for(const v of this.v)if(v.on){let rt=this.pm!==this.pmUsed;if(v.fNow!==v.fGo){v.fNow=Math.exp(Math.log(v.fNow)+gk*(Math.log(v.fGo)-Math.log(v.fNow)));if(Math.abs(v.fNow/v.fGo-1)<1e-6)v.fNow=v.fGo;rt=true}if(rt)this.design(v);v.blkPeak*=v.pkDec}
   this.pmUsed=this.pm}
  /* writes n frames (does not add); inp: the effect's mono input for these frames (or null) */
  render(L,R,n,inp,o0){o0=o0|0;if(inp&&this.wantsInput())this.input(inp,n);
   const V=this.v,mem=this.mem,bz=this.bz;
   for(let i=0;i<n;i++){if(this.blk===0)this.blockStart();let inx=0;if(this.wantsInput()&&this.inR<this.inW){inx=this.inBuf[this.inR&(kIn-1)];this.inR++}
    this.oL=0;this.oR=0;for(let k=0;k<kV;k++)if(V[k].on)this.tickVoice(k,inx);let oL=this.oL,oR=this.oR;
    const B=this.body;if(B>0){let aL=oL,aR=oR;for(let k=0;k<BODYCNT[B];k++){const b0=this.bb0[k],b2=this.bb2[k],a1=this.ba1[k],a2=this.ba2[k],z=k*4;
      let y=b0*oL+bz[z];bz[z]=-a1*y+bz[z+1];bz[z+1]=b2*oL-a2*y;aL+=this.bg[k]*y;y=b0*oR+bz[z+2];bz[z+2]=-a1*y+bz[z+3];bz[z+3]=b2*oR-a2*y;aR+=this.bg[k]*y}oL=aL;oR=aR}
    this.dcL+=.0005*(oL-this.dcL);this.dcR+=.0005*(oR-this.dcR);let yl=oL-this.dcL,yr=oR-this.dcR;
    this.prePeak=Math.max(this.prePeak,Math.max(Math.abs(yl),Math.abs(yr)));if(!Number.isFinite(yl)||!Number.isFinite(yr)){this.emergency();yl=yr=0}
    this.outLvl=Math.max(this.outLvl,Math.abs(yl));if(this.eff){yl=inx+this.mix*(yl-inx);yr=inx+this.mix*(yr-inx)}
    L[o0+i]=softLimit(yl,.9,1);R[o0+i]=softLimit(yr,.9,1);this.count++;if(++this.blk===kBlk){this.blk=0;this.blockEnd()}}}
  tickVoice(vi,inx){const v=this.v[vi],w=v.w,m=this.mask,fs=this.sr,mem=this.mem,tube=this.tube(),exc=this.exc;
   if(tube||exc===EBr){v.bAtt=Math.min(1,v.bAtt+1/(.04*fs));if(!v.held)v.bRel=Math.max(0,v.bRel-1/(.05*fs))}
   let outL,outR;
   if(tube){const T0=this.line(vi,0),nz=Math.max(this.ng,.01);let br=(.25+.55*this.bpres/100)*v.vel*v.bAtt*v.bRel;if(this.eff||exc===EAu)br+=inx;
    const yd=(1-v.tFr)*mem[T0+((w-v.tDi)&m)]+v.tFr*mem[T0+((w-v.tDi-1)&m)];v.lpz=(1-v.c)*yd+v.c*v.lpz;let wv;
    if(this.model===MR){const brn=br*(1+nz*this.rng.gauss()*.3),pd=-v.rend*v.lpz-brn,rt=clampd(.7-(.2+.3*this.hard/100)*pd,-1,1);wv=brn+pd*rt}
    else{const drive=1+3*this.hard/100,gl=v.rend*(.92+.6*Math.min(1,br/.5)),u=gl*v.lpz+.08*br*nz*this.rng.gauss();wv=Math.tanh(u*drive)/drive}
    mem[T0+(w&m)]=softLimit(wv,4,8);outL=outR=yd;v.blkPeak=Math.max(v.blkPeak,Math.abs(yd)+br)}
   else{const Bo=this.line(vi,0),No=this.line(vi,1),Ho=this.line(vi,2);let shift=0;
    if(this.nonlin>0){const dP=.05*this.nonlin/100*v.en/(v.en+.002);shift=v.nb*(1-1/(1+dP))}
    const rd=v.nb-1-shift,ri=Math.floor(rd),fr=rd-ri,yb=(1-fr)*mem[Bo+((w-1-ri)&m)]+fr*mem[Bo+((w-2-ri)&m)],yn=mem[No+((w-v.nn)&m)];
    v.lpz=(1-v.c)*yb+v.c*v.lpz;let t=v.g*v.lpz;if(this.body===3&&t>.04)t=.04+.3*(t-.04);
    const a=v.a,dx=v.dx,dy=v.dy;for(let k=0;k<v.M;k++){const y=a*t+dx[k]-a*dy[k];dx[k]=t;dy[k]=y;t=y}
    const ya=v.eta*t+v.apx-v.eta*v.apy;v.apx=t;v.apy=ya;const bref=-ya,nref=-yn;let nv;
    if(this.eff||exc===EAu)nv=inx;
    else if(exc===EBow){const dv=stkBowSpeed(this.bspd)*(v.held?1:0)-(bref+nref);nv=dv*stkBow(dv,stkBowPress(this.bpres))*.25}
    else if(exc===EBr)nv=.05*(.25+.55*this.bpres/100)*v.vel*v.bAtt*v.bRel*this.rng.gauss();
    else nv=exc===EMal?v.mal.tick():v.plk.tick();
    if(this.ng>0&&v.held)nv+=this.ng*.05*this.rng.gauss();
    mem[No+(w&m)]=softLimit(bref+nv,4,8);mem[Bo+(w&m)]=softLimit(nref+nv,4,8);v.en+=this.ea*(yb*yb-v.en);v.shiftC=shift;
    let tot=yb;if(v.nsy){const x=this.sg*yb;for(let k=0;k<v.nsy;k++){const s=v.sy[k],So=this.line(vi,3+k),y=mem[So+((w-s.D)&m)];s.lp=.8*y+.2*s.lp;
      const tt=s.g*s.lp,ya2=s.eta*tt+s.ax-s.eta*s.ay;s.ax=tt;s.ay=ya2;mem[So+(w&m)]=softLimit(ya2+x,4,8);tot+=y;s.lvl=Math.max(s.lvl,Math.abs(y))}}
    mem[Ho+(w&m)]=tot;outL=.7*(tot-mem[Ho+((w-v.Dl)&m)]);outR=.7*(tot-mem[Ho+((w-v.Dr)&m)]);v.blkPeak=Math.max(v.blkPeak,Math.abs(tot))}
   v.w=(w+1)&0x3fffffff;let gn=1;if(v.fade>0){gn=v.fade/v.fadeN;if(--v.fade===0){v.on=false;return}}this.oL+=gn*outL;this.oR+=gn*outR}
  blockEnd(){const tube=this.tube(),exc=this.exc;
   for(let k=0;k<kV;k++){const v=this.v[k];if(!v.on)continue;v.lpz=fl(v.lpz);v.apx=fl(v.apx);v.apy=fl(v.apy);v.en=fl(v.en);
    const exciting=(this.eff&&k===0)||exc===EAu||(tube?v.bRel>0:((v.held&&(exc===EBow||exc===EBr||this.noise>-89))||!v.mal.done()||!v.plk.done()));
    const young=this.count-v.born<2*(tube?v.tDi:v.Dint)+2*kBlk;if(!exciting&&!young&&v.blkPeak<1e-7)v.on=false}
   if(++this.drBlk*kBlk>=this.sr/48)this.report()}
  report(){const d=this.drV,V=this.v;let nv=null,nOn=0;for(const v of V)if(v.on){nOn++;if(!nv||v.born>nv.born)nv=v}d.fill(0);d[0]=this.model;d[5]=nOn;
   const s=clampd(fold01(this.strike/100*this.len),.02,.98),wd=.4*this.pwid/100,pk=this.pick/100;d[2]=s;d[3]=clampd(fold01(Math.max(pk-wd/2,0)*this.len),.02,.98);d[4]=clampd(fold01(Math.max(pk+wd/2,0)*this.len),.02,.98);
   d[14]=gainToDb(this.outLvl);this.outLvl=0;for(let k=0;k<6;k++)d[8+k]=-200;
   if(nv){const vi=V.indexOf(nv),v=nv,mem=this.mem;d[1]=v.fNow*this.pm;d[6]=v.nsy;d[7]=v.shiftC>0?1200*Math.log2(v.nb/Math.max(1,v.nb-v.shiftC)):0;
    for(let k=0;k<v.nsy;k++){d[8+k]=gainToDb(v.sy[k].lvl);v.sy[k].lvl=0}const m=this.mask,w=v.w;
    for(let j=0;j<32;j++){const x=j/31;let y;
     if(this.tube()){const T0=this.line(vi,0),dd=Math.trunc(x*v.tDi);y=mem[T0+((w-1-dd)&m)]}
     else{const Bo=this.line(vi,0),No=this.line(vi,1);if(x<=s){const u=x/s,d1=Math.trunc((1-u)*v.nn/2),d2=v.nn-1-d1;y=mem[No+((w-1-d1)&m)]+mem[No+((w-1-d2)&m)]}
      else{const u=(x-s)/(1-s),d1=Math.trunc(u*v.nb/2),d2=v.nb-1-d1;y=mem[Bo+((w-1-d1)&m)]+mem[Bo+((w-1-d2)&m)]}}d[16+j]=y}}
   this.drBlk=0;this.drSeq++}
  emergency(){for(let k=0;k<kV;k++){const v=this.v[k];this.clearLines(k);v.lpz=v.apx=v.apy=v.en=0;v.dx.fill(0);v.dy.fill(0);for(const s of v.sy)s.lp=s.ax=s.ay=0}this.bz.fill(0);this.dcL=this.dcR=0}
  /* nothing sounds and nothing will by itself: the worklet may skip the maths (an effect waits for input) */
  idle(){if(this.effA||this.eff)return false;for(const v of this.v)if(v.on)return false;return Math.abs(this.dcL)<1e-9&&Math.abs(this.dcR)<1e-9}
  quiet(){this.bz.fill(0);this.dcL=this.dcR=0}
  voices(){let n=0;for(const v of this.v)if(v.on)n++;return n}}
 return{Engine,aLookup,noteOfName,Rng}}
