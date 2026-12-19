/* the core: native/engine/core/latt_core.h line for line, in plain JavaScript (doubles as there, the same random generator to the
   bit), so the web engine and 421Thalamus play the same samples. Runs in the audio thread (the function is turned into text, as the
   other worklet engines) and in node for tools/native-lab/lat_check.py. Any change here goes into latt_core.h too.
   The grid: masses on a square, 2:1, round or one-row grid joined by springs (finite differences: membrane tension through the
   Laplacian K, plate stiffness through K twice), losses s0 (Decay) and s1 (High damping, frequency dependent), tuned exactly so the
   lowest mode is the note; the stability limit is kept (a note too high for the grid is lowered and the picture says so).
   Collisions: some points hit a limit (Rattle, Gap): snare wires under a skin, a loose plate, a sitar bridge, a chain. */
function latCore(){
 const kPi=Math.PI,kV=4,kMaxP=577,kBlk=32,kDrN=64,kBudget=3.9;
 const GRIDS=['8x8','12x12','16x16','24x24'],GSIDE=[8,12,16,24],SHAPES=['Square','Rectangle 2:1','Circle','String (1D)'],EDGES=['Fixed','Free','Clamped one side'];
 /* the force scale per shape x grid: a medium hit moves the grid about 1 (the Gap's unit) */
 const GN=[[.98,1.72,2.96,5.9],[.63,1.21,1.97,3.82],[.83,1.57,2.62,4.97],[.38,.54,.71,1.02]];
 const RTYPES=['Snare wires','Loose plate','Sitar buzz','Chain'],EXCS=['Mallet','Pluck','Bow','Audio'],MODES=['Instrument','Effect'],HIFIS=['Off','On'];
 /* Hi-Fi: the grid runs at twice the rate and a 7-tap half-band filter brings it back (cleaner rattle and high notes; twice the work) */
 const HB=[-0.0322,0,0.2822,0.5,0.2822,0,-0.0322];
 const NOTES=(()=>{const n=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'],o=[];for(let m=0;m<=127;m++)o.push(n[m%12]+(Math.floor(m/12)-1));return o})();
 /* the lowest mode (D1, the smallest eigenvalue above 0) and the highest (Dm) of K for each shape x grid x edge (tools/native-lab/lat_geom.py) */
 const DT=[[[[0.241229517,7.75877048],[0.152240935,7.69551813],[0.0340538006,7.71270352]],[[0.11623273,7.88376727],[0.0681483474,7.86370331],[0.0157705974,7.86901797]],[[0.0681076013,7.9318924],[0.0384294392,7.92314112],[0.00905615485,7.92542796]],[[0.0315411947,7.96845881],[0.0171102773,7.96577945],[0.0041092145,7.96646975]]],
  [[[0.50258077,7.49741923],[0.152240935,7.26197263],[0.0340538006,7.27915802]],[[0.256178629,7.74382137],[0.0681483474,7.66390246],[0.0157705974,7.66921713]],[[0.154668559,7.84533144],[0.0384294392,7.80932963],[0.00905615485,7.81161646]],[[0.0738869625,7.92611304],[0.0171102773,7.91474138],[0.0041092145,7.91543168]]],
  [[[0.285265592,7.71473441],[0.189121382,7.65148711],[0.0738532772,7.68517723]],[[0.143018271,7.85698173],[0.0899768224,7.83519727],[0.0368353587,7.8465703]],[[0.0792208385,7.92077916],[0.0496223779,7.91199493],[0.0204370434,7.9164941]],[[0.0381136834,7.96188632],[0.0232182692,7.95911551],[0.00991048459,7.96052028]]],
  [[[0.0340538006,3.9659462],[0.0384294392,3.96157056],[0.00905615485,3.96385739]],[[0.0157705974,3.9842294],[0.0171102773,3.98288972],[0.0041092145,3.98358003]],[[0.00905615485,3.99094385],[0.00963054666,3.99036945],[0.00233554634,3.99066327]],[[0.0041092145,3.99589079],[0.00428215352,3.99571785],[0.00104886191,3.99580565]]]];
 const PAR=[['tens',0,100,50],['stiff',0,100,20],['loss',.01,10,.8],['hiloss',0,100,40],['rattle',0,100,0],['gap',0,100,30],['sx',0,100,30],['sy',0,100,40],
  ['px',0,100,70],['py',0,100,60],['hard',0,100,50],['bpres',0,100,50],['bspd',0,100,50],['noise',-90,0,-90],['pwid',0,100,50],['voices',1,4,2],
  ['tune',-36,36,0],['fine',-100,100,0],['knote',0,127,48],['mix',0,100,100],['gain',-24,12,0]];
 const clampd=(v,lo,hi)=>v<lo?lo:(v>hi?hi:v),lround=x=>x<0?-Math.round(-x):Math.round(x);
 /* exp and cos of our own (plain arithmetic, the same bits in every browser, node and 421Thalamus; correct to about 1e-15) */
 const LN2H=0.6931471803691238,LN2L=1.9082149292705877e-10,IL2=1.4426950408889634;
 const kexp=x=>{if(x<-700)return 0;if(x>700)x=700;const k=Math.floor(x*IL2+.5),r=x-k*LN2H-k*LN2L;let p=1;for(let i=17;i>=1;i--)p=1+r*p/i;let s=1;if(k>0)for(let i=0;i<k;i++)s*=2;else for(let i=0;i<-k;i++)s*=.5;return p*s};
 const kcos=x=>{const t=2*kPi,k=Math.floor(x/t+.5),r=x-k*t,r2=r*r;let p=1;for(let i=30;i>=2;i-=2)p=1-r2*p/(i*(i-1));return p};
 const kpow10=x=>kexp(x*2.302585092994046),kpow2=x=>kexp(x*0.6931471805599453);
 const softLimit=(x,knee,ceil)=>{const a=Math.abs(x);if(a<=knee)return x;const room=ceil-knee,over=a-knee,y=knee+room*over/(over+room);return x<0?-y:y};
 /* xorshift32: the same numbers as latt_core.h's Rng */
 class Rng{constructor(){this.s=0x9E3779B9}seed(x){this.s=(x>>>0)||0x9E3779B9}
  next(){let x=this.s;x=(x^(x<<13))>>>0;x=(x^(x>>>17))>>>0;x=(x^(x<<5))>>>0;this.s=x;return x}
  uni(){return this.next()/4294967296}white(){return this.next()/2147483648-1}}
 class Voice{constructor(){this.on=false;this.held=false;this.note=60;this.born=0;this.vel=1;this.fade=0;this.fadeN=1;
   this.ua=new Float64Array(kMaxP);this.ub=new Float64Array(kMaxP);this.la=new Float64Array(kMaxP);this.lb=new Float64Array(kMaxP);this.cur=0;
   this.l2=0;this.m2=0;this.sa=1;this.a0=0;this.s1=0;this.inv=1;this.c1=1;this.fN=0;this.oN=0;this.hz=0;this.cap=0;
   this.eK=0;this.eW=0;this.eA=0;this.eLp=0;this.bEnv=0;this.nEnv=0;this.sz=0;this.hpL=0;this.pk=0;this.quiet=0;this.hits=0}}
 class Engine{
  constructor(sr){this.sr=sr;this.vals={};for(const q of PAR)this.vals[q[0]]=q[3];this.grA=1;this.shA=0;this.edA=0;this.rtA=0;this.exA=0;this.moA=0;this.hqA=0;this.ir=sr;
   this.nb=new Int32Array(4*kMaxP);this.deg=new Float64Array(kMaxP);this.gx=new Int32Array(kMaxP);this.gy=new Int32Array(kMaxP);this.map=new Int32Array(48*48);
   this.rp=new Int32Array(kMaxP);this.rg=new Float64Array(kMaxP);this.sp=new Int32Array(5);this.sw=new Float64Array(5);
   this.v=[];for(let i=0;i<kV;i++)this.v.push(new Voice());this.drV=new Float32Array(kDrN);this.rng=new Rng();this.gKey=-1;this.rKey=-1;this.reset()}
  reset(){for(let i=0;i<kV;i++)this.v[i]=new Voice();this.dcL=this.dcR=0;this.rng.seed(0x1A771CE5);this.count=0;this.blk=0;this.dirty=true;this.repN=0;this.pm=1;this.pmU=1;this.had=0;this.drSeq=0;
   this.inBuf=new Float64Array(8192);this.inW=0;this.inR=0;this.hbL=new Float64Array(7);this.hbR=new Float64Array(7);this.gKey=-1;this.rKey=-1;this.readAll()}
  /* the project's settings: numbers clamped to the knob's range, switches by name */
  set(P){if(!P)return;for(const q of PAR){const x=P[q[0]];if(typeof x==='number'&&Number.isFinite(x))this.vals[q[0]]=clampd(x,q[1],q[2]);else if(typeof x==='boolean')this.vals[q[0]]=clampd(x?1:0,q[1],q[2])}
   const S=(k,L)=>{const x=P[k];if(typeof x==='string')return L.indexOf(x);if(typeof x==='number'&&Number.isFinite(x))return clampd(Math.floor(x),0,L.length-1);return-1};
   let i;if((i=S('grid',GRIDS))>=0)this.grA=i;if((i=S('gshape',SHAPES))>=0)this.shA=i;if((i=S('edge',EDGES))>=0)this.edA=i;if((i=S('rtype',RTYPES))>=0)this.rtA=i;
   if((i=S('exc',EXCS))>=0)this.exA=i;if((i=S('mode',MODES))>=0)this.moA=i;if((i=S('hifi',HIFIS))>=0)this.hqA=i;if(typeof P.knote==='string'&&(i=NOTES.indexOf(P.knote))>=0)this.vals.knote=i;
   this.dirty=true}
  p(k){return this.vals[k]}
  /* the grid: active points, their 4 neighbours (missing ones point at the zero slot n), and the spring count (a fixed edge counts) */
  geometry(){const sh=this.sh,N=GSIDE[this.gr],ed=this.ed;let C=N,R=N;if(sh===3){C=2*N;R=1}else if(sh===1){R=N/2}
   this.C=C;this.R=R;let n=0;
   for(let y=0;y<R;y++)for(let x=0;x<C;x++){const dx=x+.5-C/2,dy=y+.5-R/2,ok=sh!==2||dx*dx+dy*dy<=(C/2)*(C/2);this.map[y*C+x]=ok?n:-1;if(ok){this.gx[n]=x;this.gy[n]=y;n++}}
   this.n=n;const dn=sh===3?2:4,DX=[-1,1,0,0],DY=[0,0,-1,1];
   for(let i=0;i<n;i++){const x=this.gx[i],y=this.gy[i];let d=0;
    for(let k=0;k<4;k++){let j=n;if(k<dn){const xx=x+DX[k],yy=y+DY[k];if(xx>=0&&xx<C&&yy>=0&&yy<R&&this.map[yy*C+xx]>=0){j=this.map[yy*C+xx];d+=1}
      else if(ed===0||(ed===2&&x<C/2&&(DX[k]===-1||sh===2)))d+=1}
     this.nb[4*i+k]=j}
    this.deg[i]=d}
   this.D1=DT[sh][this.gr][ed][0];this.Dm=DT[sh][this.gr][ed][1];
   for(const v of this.v){for(let i=0;i<kMaxP;i++){v.ua[i]=v.ub[i]=v.la[i]=v.lb[i]=0}}}
  /* the nearest active point to (fx, fy) in 0..1 */
  near(fx,fy){const C=this.C,R=this.R,x=lround(fx*(C-1)),y=lround(fy*(R-1));if(this.map[y*C+x]>=0)return this.map[y*C+x];
   let b=0,bd=1e30;for(let i=0;i<this.n;i++){const dx=this.gx[i]-x,dy=this.gy[i]-y,d=dx*dx+dy*dy;if(d<bd){bd=d;b=i}}return b}
  /* the rattling points: a fixed shuffle, the first Rattle share of the points; Chain gives each link its own gap */
  rattlers(){const n=this.n,r=new Rng();r.seed(0xC0111DE5);for(let i=0;i<n;i++)this.rp[i]=i;
   for(let i=n-1;i>0;i--){const j=r.next()%(i+1),t=this.rp[i];this.rp[i]=this.rp[j];this.rp[j]=t}
   this.nr=lround(this.rattle*.5*n);for(let i=0;i<n;i++)this.rg[i]=this.rt===3?.5+r.uni():1}
  readAll(){this.hq=this.hqA;this.ir=this.sr*(this.hq?2:1);const sr=this.ir,p=k=>this.vals[k];
   this.gr=this.grA;this.sh=this.shA;this.ed=this.edA;this.rt=this.rtA;this.ex=this.exA;this.mo=this.moA;if(this.mo===1)this.ex=3;
   const gk=this.gr*100+this.sh*10+this.ed+this.hq*1000;if(gk!==this.gKey){this.gKey=gk;this.geometry();this.rKey=-1;for(let j=0;j<7;j++){this.hbL[j]=0;this.hbR[j]=0}}
   this.tens=p('tens');this.stiff=p('stiff')/100;this.loss=p('loss');this.hiloss=p('hiloss')/100;this.rattle=p('rattle')/100;this.gap=p('gap')/100;
   this.hard=p('hard');this.bpres=p('bpres')/100;this.bspd=p('bspd')/100;this.ng=p('noise')>-89.5?kpow10(p('noise')/20):0;this.pwid=p('pwid')/100;
   this.tune=p('tune');this.fine=p('fine');this.knote=lround(p('knote'));this.mix=p('mix')/100;this.gain=kpow10(p('gain')/20);
   const rk=this.gKey*1000+lround(this.rattle*200)+this.rt*500000;if(rk!==this.rKey){this.rKey=rk;this.rattlers()}
   this.gTh=.03+this.gap*Math.sqrt(this.gap);
   this.si=this.near(p('sx')/100,p('sy')/100);
   /* the strike's neighbours share the force more with a soft mallet */
   const s=this.si,soft=.5*(1-this.hard/100);this.sp[0]=s;this.sw[0]=1;let ns=1;for(let k=0;k<4;k++){const j=this.nb[4*s+k];if(j<this.n){this.sp[ns]=j;this.sw[ns]=soft;ns++}}this.ns=ns;
   let ws=0;for(let k=0;k<ns;k++)ws+=this.sw[k];for(let k=0;k<ns;k++)this.sw[k]/=ws;
   const pw=this.pwid*.3,ppx=p('px')/100,ppy=p('py')/100;this.pL=this.near(clampd(ppx-pw,0,1),ppy);this.pR=this.near(clampd(ppx+pw,0,1),ppy);
   this.aHp=1-kexp(-2*kPi*2500/sr);this.szD=kexp(-1/(.004*sr));
   this.bAi=1/(.02*sr);this.bRc=kexp(-1/(.03*sr));this.nAi=1/(.01*sr);this.nRc=kexp(-1/(.05*sr))}
  noteHz(n){return 440*kpow2((n-69+this.tune+this.fine/100)/12)*kpow2((this.tens-50)/50)}
  /* the per-note part: tension and stiffness from the note, the stability limit, the force and output scales */
  design(v){const sr=this.ir,D1=this.D1,Dm=this.Dm;let f=this.noteHz(v.note)*this.pm;if(f>.2*sr)f=.2*sr;
   /* losses: the lowest mode dies in Decay, the highest High damping times faster (s1 is the frequency-dependent part, kept stable) */
   const g1=6.907755/(this.loss*sr),gm=g1*kpow10(3*this.hiloss);let s1=2*(gm-g1)/(Dm-D1);if(s1>.4/Dm)s1=.4/Dm;let s0=g1-.5*s1*D1;if(s0<0)s0=0;
   const As1=s1*D1,w0=2*kPi*f/sr,q=Math.sqrt((1+s0)*(1-s0-As1));
   const A1=2-As1-2*kcos(w0)*q,a0=this.ed===1?.01*A1:0,Ap=A1-a0,sg=8*this.stiff*this.stiff*D1/Dm;
   let l2=Ap/(D1*(1+sg)),m2=l2*sg/D1;const top=l2*Dm+m2*Dm*Dm,room=kBudget-a0-2*s1*Dm;v.cap=0;
   if(top>room){const c=room/top;l2*=c;m2*=c;v.cap=1}
   const Ae=a0+l2*D1+m2*D1*D1,cw=clampd((2-Ae-As1)/(2*q),-1,1);v.hz=Math.acos(cw)*sr/(2*kPi);
   v.l2=l2;v.m2=m2;v.a0=a0;v.s1=s1;v.inv=1/(1+s0);v.c1=1-s0;
   const sa=Math.sqrt(Ae);v.sa=sa;v.fN=sa*GN[this.sh][this.gr]*(this.hq?.5:1);v.oN=.2/sa}
  start(v,note,vel){v.on=true;v.held=true;v.note=note;v.vel=vel;v.born=this.count;v.fade=0;v.pk=0;v.quiet=0;v.sz=0;v.hits=0;
   this.design(v);
   const h=clampd(this.hard+(vel-.7)*40,0,100);let W=lround(this.ir*(4e-4+6e-3*(1-h/100)*(1-h/100)));if(W<2)W=2;
   v.eK=0;v.eW=this.ex===0?W:this.ex===1?lround(.003*this.ir):0;v.eA=(.3+.7*vel);v.eLp=0;v.bEnv=0;v.nEnv=0}
  noteOn(pitch,vel){this.update();if(!(vel>0)){this.noteOff(pitch);return}if(this.mo===1)return;
   const poly=lround(clampd(this.p('voices'),1,4));let live=0,slot=null;
   for(const v of this.v)if(v.on&&v.fade===0)live++;
   if(live>=poly){let old=null;for(const v of this.v)if(v.on&&v.fade===0&&(!old||v.born<old.born))old=v;if(old)old.fade=old.fadeN=Math.max(1,Math.trunc(.003*this.ir))}
   for(const v of this.v)if(!v.on){slot=v;break}
   if(!slot)for(const v of this.v)if(!slot||(v.fade>0&&(slot.fade===0||v.fade<slot.fade)))slot=v;
   for(let i=0;i<kMaxP;i++){slot.ua[i]=slot.ub[i]=slot.la[i]=slot.lb[i]=0}slot.cur=0;
   this.start(slot,pitch,vel)}
  noteOff(pitch){this.update();if(this.mo===1)return;for(const v of this.v)if(v.on&&v.held&&v.note===pitch)v.held=false}
  allOff(){for(const v of this.v)if(v.on){v.held=false;v.fade=v.fadeN=Math.max(1,Math.trunc(.003*this.ir))}}
  update(){if(!this.dirty)return;this.dirty=false;const og=this.gKey,om=this.mo;this.readAll();
   if(this.gKey!==og||this.mo!==om){for(const v of this.v)v.on=false;return}
   /* effect mode: a new Note (or a played note, 421Thalamus) retunes the ringing surface */
   if(this.mo===1&&this.v[0].on)this.v[0].note=this.knote;
   for(const v of this.v)if(v.on)this.design(v)}
  blockStart(){this.update();
   if(this.mo===1&&!this.v[0].on){const v=this.v[0];for(let i=0;i<kMaxP;i++){v.ua[i]=v.ub[i]=v.la[i]=v.lb[i]=0}v.cur=0;this.start(v,this.knote,1)}
   /* 421Thalamus: pm = the pitch wheel and vibrato (Instrument::pitchMod); the web engine has none, 1 */
   const pmc=this.pm!==this.pmU;if(pmc)for(const v of this.v)if(v.on)this.design(v);this.pmU=this.pm}
  /* one sample of one voice: the force at the strike, the grid step, the collisions, the two pick-ups */
  tick(v,inx,o){const n=this.n,nb=this.nb,deg=this.deg,u=v.cur?v.ub:v.ua,up=v.cur?v.ua:v.ub,Lc=v.cur?v.lb:v.la,Lp=v.cur?v.la:v.lb;
   let F=0;const ex=this.ex,si=this.si;
   if(v.eK<v.eW){if(ex===0)F=(1-kcos(2*kPi*v.eK/v.eW))*v.eA*.5;else{v.eLp+=(.15+.8*this.hard/100)*(this.rng.white()-v.eLp);F=v.eLp*v.eA*2}v.eK++}
   if(ex===2){if(v.held){v.bEnv+=this.bAi;if(v.bEnv>1)v.bEnv=1}else v.bEnv*=this.bRc;
    if(v.bEnv>1e-6){const dv=(.05+this.bspd)*v.bEnv-(u[si]-up[si])/v.sa;F+=(.05+.95*this.bpres)*v.bEnv*2*dv*.07/(.0049+dv*dv)*(this.hq?10:5)}}
   else if(ex===3)F+=inx*2;
   if(this.ng>0){if(v.held){v.nEnv+=this.nAi;if(v.nEnv>1)v.nEnv=1}else v.nEnv*=this.nRc;if(v.nEnv>1e-6)F+=this.rng.white()*this.ng*v.nEnv*.5}
   u[n]=0;Lc[n]=0;
   for(let i=0;i<n;i++){const b=4*i;Lc[i]=deg[i]*u[i]-u[nb[b]]-u[nb[b+1]]-u[nb[b+2]]-u[nb[b+3]]}
   const l2=v.l2,m2=v.m2,a0=v.a0,s1=v.s1,inv=v.inv,c1=v.c1;
   /* the step (positions past +-8 are held there: never a blow-up) */
   if(m2>0){for(let i=0;i<n;i++){const b=4*i,x=u[i],lc=Lc[i],mm=deg[i]*lc-Lc[nb[b]]-Lc[nb[b+1]]-Lc[nb[b+2]]-Lc[nb[b+3]];let y=(2*x-c1*up[i]-a0*x-l2*lc-m2*mm-s1*(lc-Lp[i]))*inv;if(y>8)y=8;else if(y<-8)y=-8;up[i]=y}}
   else for(let i=0;i<n;i++){const x=u[i],lc=Lc[i];let y=(2*x-c1*up[i]-a0*x-l2*lc-s1*(lc-Lp[i]))*inv;if(y>8)y=8;else if(y<-8)y=-8;up[i]=y}
   if(F!==0){const g=F*v.fN*inv;for(let k=0;k<this.ns;k++){const j=this.sp[k];let y=up[j]+g*this.sw[k];if(y>8)y=8;else if(y<-8)y=-8;up[j]=y}if(this.ed===1){const z=g/n;for(let i=0;i<n;i++)up[i]-=z}}
   /* the collisions: up is the new position now */
   const nr=this.nr;let sz=0;
   if(nr>0){const rt=this.rt,th=this.gTh;
    for(let k=0;k<nr;k++){const i=this.rp[k],x=up[i],g=th*this.rg[i];
     if(rt===0||rt===2){if(x<-g){const q=-g-x;up[i]=-g+(rt===0?.2:.6)*q;if(rt===0)sz+=q;v.hits++}}
     else{const a=Math.abs(x);if(a>g){const q=a-g,s=x<0?-1:1;up[i]=s*(g-(rt===1?.5:.3)*q);sz+=(rt===1?.3:.6)*q;v.hits++}}}}
   v.sz=v.sz*this.szD+sz;let hs=0;if(v.sz>1e-7){const w=this.rng.white();v.hpL+=this.aHp*(w-v.hpL);hs=(w-v.hpL)*v.sz*.3}
   const oN=v.oN,yl=(up[this.pL]-u[this.pL])*oN+hs,yr=(up[this.pR]-u[this.pR])*oN+hs;
   v.cur^=1;
   const pa=Math.abs(yl)+Math.abs(yr);if(pa>v.pk)v.pk=pa;
   let g=this.gain;if(v.fade>0){g*=v.fade/v.fadeN;if(--v.fade===0){v.on=false;return}}
   o[0]+=g*yl;o[1]+=g*yr}
  render(L,R,n,inp,o0){o0=o0|0;const o=this.o2||(this.o2=new Float64Array(2));
   if(inp)for(let i=0;i<n;i++){this.inBuf[this.inW&8191]=inp[i];this.inW++}
   for(let i=0;i<n;i++){if(this.blk===0)this.blockStart();
    let inx=0;if(this.ex===3&&this.inR<this.inW){inx=this.inBuf[this.inR&8191];this.inR++}
    let sl,sr2;if(!this.hq){o[0]=0;o[1]=0;for(let k=0;k<kV;k++)if(this.v[k].on)this.tick(this.v[k],inx,o);sl=o[0];sr2=o[1]}
    else{const hl=this.hbL,hr=this.hbR;for(let s=0;s<2;s++){o[0]=0;o[1]=0;for(let k=0;k<kV;k++)if(this.v[k].on)this.tick(this.v[k],inx,o);for(let j=6;j>0;j--){hl[j]=hl[j-1];hr[j]=hr[j-1]}hl[0]=o[0];hr[0]=o[1]}
     sl=0;sr2=0;for(let j=0;j<7;j++){sl+=HB[j]*hl[j];sr2+=HB[j]*hr[j]}}
    this.dcL+=.0005*(sl-this.dcL);this.dcR+=.0005*(sr2-this.dcR);let yl=sl-this.dcL,yr=sr2-this.dcR;
    if(!Number.isFinite(yl)||!Number.isFinite(yr)){this.emergency();yl=yr=0}
    if(this.mo===1){yl=inx+this.mix*(yl-inx);yr=inx+this.mix*(yr-inx)}
    L[o0+i]=softLimit(yl,.9,1);R[o0+i]=softLimit(yr,.9,1);this.count++;
    if(++this.blk===kBlk){this.blk=0;this.blockEnd()}}}
  input(x,n){for(let i=0;i<n;i++){this.inBuf[this.inW&8191]=x[i];this.inW++}}
  blockEnd(){for(const v of this.v){if(!v.on)continue;
    const exciting=v.eK<v.eW||(this.ex===2&&v.bEnv>1e-6)||(this.ng>0&&v.nEnv>1e-6)||this.mo===1;
    if(v.pk<1e-6)v.quiet+=kBlk;else v.quiet=0;v.pk=0;if(!exciting&&v.quiet>4096)v.on=false}
   this.repN+=kBlk;if(this.repN>=this.sr/30){this.repN=0;let n=0;for(const v of this.v)if(v.on)n++;if(n||this.had){this.had=n?1:0;this.report()}}}
  /* the display report (64 numbers): [0] voices, [1] newest Hz, [2] shape, [3] cols, [4] rows, [5] lowered (1), [6] rattle hits,
     [7] exciting, [8..56] 7 x 7 heights of the newest voice (-9: outside a round grid), [57] its largest height, [58..63] 0 */
  report(){let nv=null,n=0;for(const v of this.v)if(v.on){n++;if(!nv||v.born>nv.born)nv=v}
   const d=this.drV;d.fill(0);d[0]=n;d[2]=this.sh;d[3]=this.C;d[4]=this.R;
   if(nv){d[1]=nv.hz;d[5]=nv.cap;d[6]=nv.hits;d[7]=nv.eK<nv.eW||nv.bEnv>.01||this.mo===1?1:0;nv.hits=0;const u=nv.cur?nv.ub:nv.ua;let mx=0;
    for(let j=0;j<7;j++)for(let i=0;i<7;i++){let k;if(this.R===1){const x=lround((j*7+i)*(this.C-1)/48);k=this.map[x]}else{const x=lround(i*(this.C-1)/6),y=lround(j*(this.R-1)/6);k=this.map[y*this.C+x]}
     const h=k>=0?u[k]:-9;d[8+j*7+i]=h;if(k>=0&&Math.abs(h)>mx)mx=Math.abs(h)}
    d[57]=mx}
   this.drSeq++}
  emergency(){for(const v of this.v){for(let i=0;i<kMaxP;i++){v.ua[i]=v.ub[i]=v.la[i]=v.lb[i]=0}v.sz=0}this.dcL=this.dcR=0;for(let j=0;j<7;j++){this.hbL[j]=0;this.hbR[j]=0}}
  quiet(){for(const v of this.v)v.on=false;this.dcL=this.dcR=0}
  voices(){let n=0;for(const v of this.v)if(v.on)n++;return n}
  wantsInput(){return this.ex===3||this.exA===3||this.moA===1}}
 return{Engine,kexp,kcos,PAR,GRIDS,SHAPES,EDGES,RTYPES,EXCS,MODES,HIFIS,NOTES}}
/* end latCore */
