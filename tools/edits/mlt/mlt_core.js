/* the core: native/instruments/mlth.cpp line for line, in plain JavaScript (doubles as there, the same random generator to the
   bit), so the web engine and 421Thalamus play the same samples. Runs in the audio thread (the function is turned into text, as
   the other worklet engines) and in node for tools/native-lab/mlt_check.py. Any change here goes into mlth.cpp too. */
function mltCore(){
 const kPi=Math.PI,kV=8,kB=8,kL=4,kBlk=32,kLine=8192,kLM=kLine-1,kH=8192,kHM=kH-1,kDrN=64,kStk=16;
 const NTYPES=['White','Coloured','Crackle','Pulse'],TPLS=['Bells','Chimes','Tines','Harp','Metal bar','Marimba','Glass','Gong','Custom'];
 const OTYPES=['String','Tube','Plate','Membrane','Box','Spring'],ROUTES=['Parallel','Modal into Object','Object into Modal'],VMODES=['Poly','Mono','Legato'];
 /* the templates: 8 band ratios (x the note) and levels (%); Custom reads r1..r8 and g1..g8 */
 const TR=[[.5,1,1.183,1.506,2,2.514,2.662,3.011],[1,2.756,5.404,8.933,13.345,2,3,4],[1,2,3,4.01,5.02,7.03,14,6.97],[1,2,3,4,5,6,7,8],
  [1,1.003,2.756,2.765,5.404,5.42,8.933,13.345],[1,3.99,9.95,15.8,2.01,5,7.9,12.1],[1,2.32,4.25,6.63,9.38,12.6,1.002,2.325],[1,1.52,1.97,2.43,2.98,3.43,4.12,5.27]];
 const TG=[[70,100,75,55,80,45,40,35],[60,80,100,70,50,35,30,25],[100,35,18,10,6,30,14,12],[100,60,42,30,22,16,12,9],
  [100,70,70,50,45,30,25,18],[100,45,20,8,10,6,4,3],[100,70,50,35,25,15,60,40],[100,80,75,65,60,55,45,35]];
 /* the objects: lines, their ratios, the loop's sign (-1: a closed tube, odd harmonics), fixed extra dispersion */
 const ON=[1,1,4,4,4,2],ORT=[[1,1,1,1],[1,1,1,1],[1,1.581,2,2.236],[1,1.593,2.136,2.296],[1,1.414,1.732,2],[1,1.003,1,1]],OSG=[1,-1,1,1,1,1],ODX=[0,0,0,0,0,.6];
 const PAR=[['imp',0,100,80],['ihard',0,100,50],['idiff',0,100,0],['nlev',0,100,0],['ncol',0,100,50],['nrate',1,2000,30],['natt',0,2000,2],['ndec',1,5000,300],
  ['nsus',0,100,0],['nrel',1,5000,200],['ndel',0,500,0],['vsens',0,100,50],['mlev',0,100,70],['mdec',.01,20,2],['mtilt',-100,100,0],['mpick',0,100,0],
  ['r1',.25,16,1],['r2',.25,16,1.003],['r3',.25,16,2.756],['r4',.25,16,2.765],['r5',.25,16,5.404],['r6',.25,16,5.42],['r7',.25,16,8.933],['r8',.25,16,13.345],
  ['g1',0,100,100],['g2',0,100,70],['g3',0,100,70],['g4',0,100,50],['g5',0,100,45],['g6',0,100,30],['g7',0,100,25],['g8',0,100,18],
  ['olev',0,100,50],['osize',.25,4,1],['odec',.01,20,1.2],['olow',-100,100,0],['ohigh',-100,100,-40],['odisp',0,100,0],['ocoup',0,100,30],['ocoll',0,100,0],
  ['opos',0,100,20],['opmod',0,100,0],['xlev',0,100,0],['spread',0,100,50],['rdamp',0,100,30],['gain',-24,12,0],['voices',1,8,4],['glide',0,2000,0],
  ['tune',-36,36,0],['fine',-100,100,0]];
 const clampd=(v,lo,hi)=>v<lo?lo:(v>hi?hi:v),lround=x=>x<0?-Math.round(-x):Math.round(x),idx=(L,s)=>{const i=L.indexOf(String(s));return i};
 const softLimit=(x,knee,ceil)=>{const a=Math.abs(x);if(a<=knee)return x;const room=ceil-knee,over=a-knee,y=knee+room*over/(over+room);return x<0?-y:y};
 const ap1Phase=(a,w)=>-w+2*Math.atan(a*Math.sin(w)/(1+a*Math.cos(w)));
 const flush=x=>Math.abs(x)<1e-30?0:x;
 /* xorshift32: the same numbers as mlth.cpp's Rng */
 class Rng{constructor(){this.s=0x9E3779B9}seed(x){this.s=(x>>>0)||0x9E3779B9}
  next(){let x=this.s;x=(x^(x<<13))>>>0;x=(x^(x>>>17))>>>0;x=(x^(x<<5))>>>0;this.s=x;return x}
  uni(){return this.next()/4294967296}white(){return this.next()/2147483648-1}}
 class Voice{constructor(){this.on=false;this.held=false;this.note=60;this.born=0;this.vel=1;this.amp=1;this.fGo=261.6;this.fNow=261.6;this.fade=0;this.fadeN=1;
   this.iW=0;this.iK=0;this.iNorm=0;this.iD=0;this.nSt=3;this.nEnv=0;this.nDl=0;this.nLp=0;this.ph=0;
   this.bOn=new Int8Array(kB);this.c1=new Float64Array(kB);this.c2=new Float64Array(kB);this.cth=new Float64Array(kB);this.sn=new Float64Array(kB);this.gin=new Float64Array(kB);this.gl=new Float64Array(kB);this.gr=new Float64Array(kB);
   this.y1=new Float64Array(kB);this.y2=new Float64Array(kB);
   this.lOn=new Int8Array(kL);this.buf=new Float64Array(kL*kLine);this.wp=0;this.dr=new Float64Array(kL);this.d0=new Float64Array(kL);this.gL=new Float64Array(kL);this.gM=new Float64Array(kL);this.gH=new Float64Array(kL);
   this.sl=new Float64Array(kL);this.sh=new Float64Array(kL);this.apx=new Float64Array(kL*4);this.apy=new Float64Array(kL*4);this.pl=new Float64Array(kL);this.pr=new Float64Array(kL);this.zs=new Float64Array(kL);
   this.hist=new Float64Array(kH);this.hp=0;this.hP=0;this.r2=0;this.pk=0;this.env=0;this.pmf=1;this.quiet=0;this.maxD=0;this.lvB=new Float64Array(kL)}}
 class Engine{
  constructor(sr){this.sr=sr;this.vals={};for(const q of PAR)this.vals[q[0]]=q[3];this.ntA=0;this.tpA=4;this.otA=2;this.roA=0;this.vmA=0;
   this.v=[];for(let i=0;i<kV;i++)this.v.push(new Voice());this.drV=new Float32Array(kDrN);this.rng=new Rng();this.stk=new Int32Array(kStk);this.reset()}
  reset(){for(let i=0;i<kV;i++)this.v[i]=new Voice();this.dcL=this.dcR=0;this.rng.seed(0x5EED4D4C);this.count=0;this.blk=0;this.dirty=true;this.nStk=0;this.repN=0;this.pm=1;this.pmU=1;this.had=0;this.drSeq=0;this.readAll()}
  /* the project's settings: numbers clamped to the knob's range, switches by name */
  set(P){if(!P)return;for(const q of PAR){const x=P[q[0]];if(typeof x==='number'&&Number.isFinite(x))this.vals[q[0]]=clampd(x,q[1],q[2]);else if(typeof x==='boolean')this.vals[q[0]]=clampd(x?1:0,q[1],q[2])}
   const S=(k,L)=>{const x=P[k];if(typeof x==='string'){const i=idx(L,x);return i}if(typeof x==='number'&&Number.isFinite(x))return clampd(Math.floor(x),0,L.length-1);return-1};
   let i;if((i=S('ntype',NTYPES))>=0)this.ntA=i;if((i=S('mtpl',TPLS))>=0)this.tpA=i;if((i=S('otype',OTYPES))>=0)this.otA=i;if((i=S('route',ROUTES))>=0)this.roA=i;if((i=S('vmode',VMODES))>=0)this.vmA=i;
   this.dirty=true}
  p(k){return this.vals[k]}
  readAll(){const sr=this.sr,p=k=>this.vals[k];
   this.nt=this.ntA;this.tp=this.tpA;this.ot=this.otA;this.ro=this.roA;this.vm=this.vmA;
   this.imp=p('imp')/100;this.ihard=p('ihard');this.idiff=p('idiff')/100;this.nlev=p('nlev')/100;this.vsens=p('vsens')/100;
   const fc=Math.min(100*Math.pow(2,p('ncol')*.073),.45*sr);this.aC=1-Math.exp(-2*kPi*fc/sr);this.nNorm=Math.sqrt((2-this.aC)/this.aC);this.nRate=p('nrate')/sr;
   this.nAinc=1/Math.max(1,p('natt')*1e-3*sr);this.nDc=Math.exp(-4.6/Math.max(1,p('ndec')*1e-3*sr));this.nSus=p('nsus')/100;this.nRc=Math.exp(-4.6/Math.max(1,p('nrel')*1e-3*sr));this.nDelN=lround(p('ndel')*1e-3*sr);
   this.mlev=p('mlev')/100;this.mdec=p('mdec');this.mtilt=p('mtilt')/100;this.mpick=p('mpick')/100;
   this.olev=p('olev')/100;this.osize=p('osize');this.odec=p('odec');this.olow=p('olow');this.ohigh=p('ohigh');this.odisp=p('odisp')/100;this.ocoup=p('ocoup')/100;this.ocoll=p('ocoll')/100;this.opos=p('opos')/100;this.opmod=p('opmod')/100;
   this.xlev=p('xlev')/100;this.spread=p('spread')/100;this.rdamp=p('rdamp')/100;this.gain=Math.pow(10,p('gain')/20);this.glideMs=p('glide');this.tune=p('tune');this.fine=p('fine');
   this.aL=1-Math.exp(-2*kPi*250/sr);this.aH=1-Math.exp(-2*kPi*3000/sr);
   this.ratio=new Float64Array(kB);this.bg=new Float64Array(kB);
   for(let k=0;k<kB;k++){if(this.tp<8){this.ratio[k]=TR[this.tp][k];this.bg[k]=TG[this.tp][k]/100}else{this.ratio[k]=p('r'+(k+1));this.bg[k]=p('g'+(k+1))/100}
    const pf=1-this.mpick+this.mpick*Math.min(1,1.6*Math.abs(Math.sin(kPi*(k+1)*.21)));this.bg[k]*=pf}
   this.nl=ON[this.ot];this.osg=OSG[this.ot];this.apA=-.7*Math.min(1,this.odisp+ODX[this.ot]);
   this.thC=(1-.95*this.ocoll)*.6;const th=this.ocoup*kPi/4;this.cc=Math.cos(th);let Tx=.2;if(this.mlev>0&&this.mdec>Tx)Tx=this.mdec;if(this.olev>0&&this.odec>Tx)Tx=this.odec;this.nSc=.015*Math.sqrt(.2/Tx);this.ss=this.nl===4?Math.sin(th)/Math.sqrt(3):Math.sin(th);this.oin=4}
  noteHz(n){return 440*Math.pow(2,(n-69+this.tune+this.fine/100)/12)}
  /* the per-note part: band and line coefficients from the note's frequency now; keeps the states */
  design(v,keep){const sr=this.sr,rel=v.held?1:1-.97*this.rdamp,f=v.fNow*this.pm,sp=this.spread;
   for(let k=0;k<kB;k++){const fr=f*this.ratio[k];if(fr>=.45*sr||this.bg[k]<=0){v.bOn[k]=0;v.y1[k]=v.y2[k]=0;continue}
    let T=this.mdec*Math.pow(this.ratio[k],this.mtilt)*rel;if(T<.005)T=.005;const r=Math.pow(10,-3/(T*sr)),th=2*kPi*fr/sr;
    v.cth[k]=Math.cos(th);v.c1[k]=2*r*v.cth[k];v.c2[k]=r*r;v.sn[k]=Math.sin(th);v.gin[k]=v.sn[k]*this.bg[k];
    const pn=sp*(k%2?1:-1)*(.3+.7*k/7),a=(pn+1)*kPi/4;v.gl[k]=Math.cos(a)*Math.SQRT2;v.gr[k]=Math.sin(a)*Math.SQRT2;
    if(!keep||!v.bOn[k]){v.y1[k]=v.y2[k]=0}v.bOn[k]=1}
   this.lines(v,keep,rel)}
  lines(v,keep,rel){const sr=this.sr,f=v.fNow*this.pm*v.pmf*this.osize,sp=this.spread;v.maxD=0;
   for(let i=0;i<kL;i++){if(i>=this.nl){v.lOn[i]=0;continue}const fi=f*ORT[this.ot][i];if(fi>=.45*sr){v.lOn[i]=0;continue}
    let D0=this.osg<0?sr/(2*fi):sr/fi;if(D0>kLine-8)D0=kLine-8;
    let Tm=this.odec*rel,Tl=Tm*Math.pow(2,this.olow/33.3),Th=Tm*Math.pow(2,this.ohigh/33.3);if(Tm<.003)Tm=.003;if(Tl<.003)Tl=.003;if(Th<.003)Th=.003;
    const ps=D0/sr;v.gL[i]=Math.pow(10,-3*ps/Tl);v.gM[i]=Math.pow(10,-3*ps/Tm);v.gH[i]=Math.pow(10,-3*ps/Th);
    const w=2*kPi*fi/sr,cw=Math.cos(w),sw=Math.sin(w);
    const lp=a=>{const b=1-a,dr=1-b*cw,di=b*sw,m=dr*dr+di*di;return[a*dr/m,-a*di/m]};const A=lp(this.aL),B=lp(this.aH);
    const re=v.gL[i]*A[0]+v.gM[i]*(B[0]-A[0])+v.gH[i]*(1-B[0]),im=v.gL[i]*A[1]+v.gM[i]*(B[1]-A[1])+v.gH[i]*(0-B[1]);
    const pd=-Math.atan2(im,re)/w+4*(-ap1Phase(this.apA,w)/w);let dr=D0-pd;if(dr<2)dr=2;v.dr[i]=dr;v.d0[i]=D0;if(D0>v.maxD)v.maxD=D0;
    const pn=this.nl>1?sp*(i%2?1:-1)*(i<2?.5:1):0,a=(pn+1)*kPi/4;v.pl[i]=Math.cos(a)*Math.SQRT2;v.pr[i]=Math.sin(a)*Math.SQRT2;
    if(!keep||!v.lOn[i]){const o=i*kLine;for(let j=0;j<kLine;j++)v.buf[o+j]=0;v.sl[i]=v.sh[i]=0;for(let j=0;j<4;j++)v.apx[i*4+j]=v.apy[i*4+j]=0}v.lOn[i]=1}
   v.r2=this.nl===1?sp*.25:0;v.hP=lround(this.opos*.5*v.dr[0])}
  start(v,note,vel,from,keep){v.on=true;v.held=true;v.note=note;v.vel=vel;v.born=this.count;v.fade=0;
   v.amp=1-this.vsens+this.vsens*vel;v.fGo=this.noteHz(note);v.fNow=(this.glideMs>0&&from>0)?from:v.fGo;v.pmf=1;v.env=0;v.pk=0;v.quiet=0;
   if(!keep){v.hp=0;for(let j=0;j<kH;j++)v.hist[j]=0;v.wp=0;v.nLp=0;v.ph=0}
   this.design(v,keep);this.excite(v)}
  excite(v){const h=clampd(this.ihard+(v.vel-.7)*this.vsens*60,0,100);let W=lround(this.sr*(6e-3*Math.pow(.03,h/100)+.025*this.idiff));if(W<3)W=3;
   v.iW=W;v.iK=0;v.iNorm=1/W*(1+this.idiff*(.5*Math.sqrt(W)-1));v.iD=this.idiff;
   if(this.nlev>0){v.nEnv=0;v.nDl=this.nDelN;v.nSt=v.nDl>0?-1:0}else{v.nSt=3;v.nEnv=0}}
  noteOn(pitch,vel){this.update();if(!(vel>0)){this.noteOff(pitch);return}
   if(this.vm>0){let j=0;for(let i=0;i<this.nStk;i++)if(this.stk[i]!==pitch)this.stk[j++]=this.stk[i];this.nStk=j;if(this.nStk>=kStk){for(let i=1;i<kStk;i++)this.stk[i-1]=this.stk[i];this.nStk=kStk-1}this.stk[this.nStk++]=pitch;
    const v=this.v[0];for(let i=1;i<kV;i++)if(this.v[i].on){const u=this.v[i];u.held=false;u.fade=u.fadeN=Math.max(1,Math.trunc(.003*this.sr))}
    if(v.on&&v.fade===0&&this.vm===2&&v.held){v.note=pitch;v.fGo=this.noteHz(pitch);if(this.glideMs<=0){v.fNow=v.fGo;this.design(v,true)}return}
    this.start(v,pitch,vel,v.on?v.fNow:-1,v.on&&v.fade===0);return}
   const poly=lround(clampd(this.p('voices'),1,8));let live=0,slot=null;
   for(const v of this.v)if(v.on&&v.fade===0)live++;
   let from=-1,nb=-1;for(const v of this.v)if(v.on&&v.born>nb){nb=v.born;from=v.fNow}
   if(live>=poly){let old=null;for(const v of this.v)if(v.on&&v.fade===0&&(!old||v.born<old.born))old=v;if(old)old.fade=old.fadeN=Math.max(1,Math.trunc(.003*this.sr))}
   for(const v of this.v)if(!v.on){slot=v;break}
   if(!slot)for(const v of this.v)if(!slot||(v.fade>0&&(slot.fade===0||v.fade<slot.fade)))slot=v;
   this.start(slot,pitch,vel,from,false)}
  release(v){v.held=false;if(v.nSt===-1)v.nSt=3;else if(v.nSt===0||v.nSt===1)v.nSt=2;this.design(v,true)}
  noteOff(pitch){this.update();
   if(this.vm>0){let j=0;for(let i=0;i<this.nStk;i++)if(this.stk[i]!==pitch)this.stk[j++]=this.stk[i];this.nStk=j;const v=this.v[0];
    if(v.on&&v.held&&v.note===pitch){if(this.nStk>0){const n=this.stk[this.nStk-1];v.note=n;v.fGo=this.noteHz(n);if(this.glideMs<=0){v.fNow=v.fGo;this.design(v,true)}}else this.release(v)}return}
   for(const v of this.v)if(v.on&&v.held&&v.note===pitch)this.release(v)}
  allOff(){this.nStk=0;for(const v of this.v)if(v.on){v.held=false;v.fade=v.fadeN=Math.max(1,Math.trunc(.003*this.sr))}}
  update(){if(!this.dirty)return;this.dirty=false;const oOt=this.ot;this.readAll();
   for(const v of this.v)if(v.on){this.design(v,this.ot===oOt)}}
  blockStart(){this.update();
   /* 421Thalamus: pm = the pitch wheel and vibrato (Instrument::pitchMod); the web engine has none, 1 */
   const pmc=this.pm!==this.pmU;
   const gk=this.glideMs>0?1-Math.exp(-kBlk/(this.glideMs*1e-3*this.sr/3)):1;
   for(const v of this.v)if(v.on){let rt=pmc;
    if(v.fNow!==v.fGo){v.fNow=Math.exp(Math.log(v.fNow)+gk*(Math.log(v.fGo)-Math.log(v.fNow)));if(Math.abs(v.fNow/v.fGo-1)<1e-6)v.fNow=v.fGo;rt=true}
    if(this.opmod>0){const pm=1+.03*this.opmod*Math.min(1,v.env*2);if(pm!==v.pmf){v.pmf=pm;if(!rt)this.lines(v,true,v.held?1:1-.97*this.rdamp)}}
    if(rt)this.design(v,true)}
   this.pmU=this.pm}
  tick(v,o){const rng=this.rng;let ex=0;
   if(v.iK<v.iW){const e=1-Math.cos(2*kPi*v.iK/v.iW);let s=e*v.iNorm*v.amp*this.imp;if(v.iD>0)s*=1-v.iD+v.iD*2*rng.white();ex+=s;v.iK++}
   if(v.nSt!==3){if(v.nSt===-1){if(--v.nDl<=0)v.nSt=0}
    else{if(v.nSt===0){v.nEnv+=this.nAinc;if(v.nEnv>=1){v.nEnv=1;v.nSt=1}}else if(v.nSt===1)v.nEnv=this.nSus+(v.nEnv-this.nSus)*this.nDc;else{v.nEnv*=this.nRc;if(v.nEnv<1e-5){v.nEnv=0;v.nSt=3}}
     let src;
     if(this.nt===0)src=rng.white();
     else if(this.nt===1){v.nLp+=this.aC*(rng.white()-v.nLp);src=v.nLp*this.nNorm}
     else if(this.nt===2){let s=0;if(rng.uni()<this.nRate)s=3*rng.white();v.nLp+=this.aC*(s-v.nLp);src=v.nLp*Math.min(4,this.nNorm)}
     else{const dt=v.fNow/this.sr;v.ph+=dt;if(v.ph>=1)v.ph-=1;const t=v.ph;let b=0;if(t<dt){const x=t/dt;b=x+x-x*x-1}else if(t>1-dt){const x=(t-1)/dt;b=x*x+x+x+1}v.nLp+=this.aC*((2*t-1-b)-v.nLp);src=v.nLp*.2}
     ex+=src*v.nEnv*this.nlev*this.nSc*v.amp}}
   this.mL=this.mR=this.ms=this.oL=this.oR=this.os=0;
   if(this.ro===2){this.objectT(v,ex);this.modalT(v,this.os*.02)}else{this.modalT(v,ex);this.objectT(v,this.ro===1?this.ms*.02:ex)}
   const os=this.os;
   let l=this.xlev*ex+this.mlev*.25*this.mL+this.olev*this.oL,r=this.xlev*ex+this.mlev*.25*this.mR+this.olev*this.oR;
   const pa=Math.abs(l)+Math.abs(r);if(pa>v.pk)v.pk=pa;const ao=Math.abs(os);if(ao>v.env)v.env=ao;else v.env*=.9995;
   let g=this.gain;if(v.fade>0){g*=v.fade/v.fadeN;if(--v.fade===0){v.on=false;return}}
   o[0]+=g*l;o[1]+=g*r}
  modalT(v,x){let mL=0,mR=0,ms=0;for(let k=0;k<kB;k++){if(!v.bOn[k])continue;const y=v.c1[k]*v.y1[k]-v.c2[k]*v.y2[k]+v.gin[k]*x;v.y2[k]=v.y1[k];v.y1[k]=y;mL+=v.gl[k]*y;mR+=v.gr[k]*y;ms+=y}this.mL=mL;this.mR=mR;this.ms=ms}
  objectT(v,x){const b=v.buf,wp=v.wp;let xin=x;if(v.hP>=1)xin=x-v.hist[(v.hp-v.hP)&kHM];v.hist[v.hp]=x;v.hp=(v.hp+1)&kHM;let oL=0,oR=0,os=0;
   for(let i=0;i<kL;i++){if(!v.lOn[i]){v.zs[i]=0;continue}const o=i*kLine,q=wp-v.dr[i],i0=Math.floor(q),fr=q-i0,rd=b[o+(i0&kLM)]*(1-fr)+b[o+((i0+1)&kLM)]*fr;
    v.sl[i]+=this.aL*(rd-v.sl[i]);v.sh[i]+=this.aH*(rd-v.sh[i]);let z=v.gL[i]*v.sl[i]+v.gM[i]*(v.sh[i]-v.sl[i])+v.gH[i]*(rd-v.sh[i]);
    const a=this.apA;for(let j=0;j<4;j++){const t=a*z+v.apx[i*4+j]-a*v.apy[i*4+j];v.apx[i*4+j]=z;v.apy[i*4+j]=t;z=t}
    if(this.ocoll>0){const az=Math.abs(z),th=this.thC;if(az>th)z=(z<0?-1:1)*(th-(az-th)*.6)}
    if(z>8)z=8;else if(z<-8)z=-8;z*=this.osg;v.zs[i]=z;
    let rr=rd;if(v.r2>0){const q2=q+v.r2*v.dr[i],j0=Math.floor(q2),f2=q2-j0;rr=b[o+(j0&kLM)]*(1-f2)+b[o+((j0+1)&kLM)]*f2}
    oL+=v.pl[i]*rd;oR+=v.pr[i]*rr;os+=rd;const ar=Math.abs(rd);if(ar>v.lvB[i])v.lvB[i]=ar}
   /* coupling: an orthogonal mix (cos I + sin P, P antisymmetric and orthogonal), so it moves energy between the lines and never adds or loses any */
   const zs=v.zs,cc=this.cc,ss=this.ss,xi=xin*this.oin;
   if(this.nl===4){const a0=zs[0],a1=zs[1],a2=zs[2],a3=zs[3];
    b[wp]=cc*a0+ss*(a1+a2+a3)+xi;b[kLine+wp]=cc*a1+ss*(-a0-a2+a3)+xi;b[2*kLine+wp]=cc*a2+ss*(-a0+a1-a3)+xi;b[3*kLine+wp]=cc*a3+ss*(-a0-a1+a2)+xi}
   else if(this.nl===2){const a0=zs[0],a1=zs[1];b[wp]=cc*a0+ss*a1+xi;b[kLine+wp]=cc*a1-ss*a0+xi}
   else b[wp]=zs[0]+xi;v.wp=(wp+1)&kLM;this.oL=oL;this.oR=oR;this.os=os}
  render(L,R,n,inp,o0){o0=o0|0;const o=this.o2||(this.o2=new Float64Array(2));
   for(let i=0;i<n;i++){if(this.blk===0)this.blockStart();o[0]=o[1]=0;
    for(const v of this.v)if(v.on)this.tick(v,o);
    this.dcL+=.0005*(o[0]-this.dcL);this.dcR+=.0005*(o[1]-this.dcR);let yl=o[0]-this.dcL,yr=o[1]-this.dcR;
    if(!Number.isFinite(yl)||!Number.isFinite(yr)){this.emergency();yl=yr=0}
    L[o0+i]=softLimit(yl,.9,1);R[o0+i]=softLimit(yr,.9,1);this.count++;
    if(++this.blk===kBlk){this.blk=0;this.blockEnd()}}}
  blockEnd(){for(const v of this.v)if(v.on){
    for(let k=0;k<kB;k++){v.y1[k]=flush(v.y1[k]);v.y2[k]=flush(v.y2[k])}
    const exciting=v.iK<v.iW||(v.nSt!==3&&(v.nSt<=0||v.nEnv>1e-5));
    if(v.pk<1e-6)v.quiet+=kBlk;else v.quiet=0;v.pk=0;
    if(!exciting&&v.quiet>v.maxD+256)v.on=false}
   this.repN+=kBlk;if(this.repN>=this.sr/30){this.repN=0;let n=0;for(const v of this.v)if(v.on)n++;if(n||this.had){this.had=n?1:0;this.report()}}}
  /* the display report (the same 64 numbers as 421Thalamus's 'di'): [0] voices sounding, [1] newest voice Hz, [2] its noise envelope,
     [3] template, [4] object, [5] routing, [6] impact sounding, [7] voice mode, [8..15] band levels dB, [16..47] the first line's shape
     (32 points along the loop), [48..51] line levels dB */
  report(){let nv=null,n=0;for(const v of this.v)if(v.on){n++;if(!nv||v.born>nv.born)nv=v}const d=this.drV;d.fill(0);
   d[0]=n;d[1]=nv?nv.fNow:0;d[2]=nv?nv.nEnv:0;d[3]=this.tp;d[4]=this.ot;d[5]=this.ro;d[6]=nv&&nv.iK<nv.iW?1:0;d[7]=this.vm;
   for(let k=0;k<kB;k++){let a=0;for(const v of this.v)if(v.on&&v.bOn[k]){const s2=Math.max(v.sn[k]*v.sn[k],1e-6),A=(v.y1[k]*v.y1[k]+v.y2[k]*v.y2[k]-2*v.cth[k]*v.y1[k]*v.y2[k])/s2*this.bg[k]*this.bg[k];if(A>a)a=A}d[8+k]=a>0?10*Math.log10(a):-200}
   if(nv&&nv.lOn[0]){for(let j=0;j<32;j++){const q=nv.wp-1-nv.dr[0]*j/32,i0=Math.floor(q);d[16+j]=nv.buf[i0&kLM]}}
   for(let i=0;i<kL;i++){let a=0;for(const v of this.v)if(v.on&&v.lvB[i]>a)a=v.lvB[i];d[48+i]=a>0?20*Math.log10(a):-200;for(const v of this.v)v.lvB[i]=0}
   this.drSeq++}
  emergency(){for(const v of this.v){v.y1.fill(0);v.y2.fill(0);v.buf.fill(0);v.sl.fill(0);v.sh.fill(0);v.apx.fill(0);v.apy.fill(0);v.hist.fill(0)}this.dcL=this.dcR=0}
  quiet(){for(const v of this.v)v.on=false;this.dcL=this.dcR=0}
  voices(){let n=0;for(const v of this.v)if(v.on)n++;return n}
  wantsInput(){return false}}
 return{Engine,PAR,NTYPES,TPLS,OTYPES,ROUTES,VMODES,TR,TG,ON,ORT}}
/* end mltCore */
