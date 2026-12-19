/* the core: native/instruments/topo.cpp line for line, in plain JavaScript (doubles as there, the same random generator to the
   bit), so the web engine and 421Thalamus play the same samples. Runs in the audio thread (the function is turned into text, as
   the other worklet engines), on the page (the picture builds the same landscape) and in node for tools/native-lab/tpg_check.py.
   Any change here goes into topo.cpp too. */
function tpgCore(){
 const kPi=Math.PI,kV=8,kBlk=32,kT=64,kTM=kT-1,kR=16,kRM=kR-1,kS=4096,kDrN=64,kStk=16,kTr=16,kHB=47,kHR=64,kHRM=kHR-1;
 const TERR=['Hills','Waves','Ridges','Crater','Saddle','Dunes','Plateaus','Organ','Noise','Fractal'];
 const SHAPES=['Ellipse','Lissajous','Rose','Epicycle','Attractor'],RATIOS=['1:1','1:2','2:1','2:3','3:2','3:4','3:5','4:5','5:4','5:7','7:5'];
 const RA=[1,1,2,2,3,3,3,4,5,5,7],RB=[1,2,1,3,2,4,5,5,4,7,5];
 const FMODES=['Low-pass','Band-pass','High-pass','Off'],VMODES=['Poly','Mono','Legato'],QUAL=['Standard','Hi-Fi'];
 /* the half-band filter of Hi-Fi (47 taps, Kaiser 8): the odd taps from the edge to the middle; the even ones are 0 */
 const HB=[-3.2368087846022732e-05,0.00021460425686417524,-0.00069000360080541043,0.0016906510319408036,-0.0035394678469438628,0.0066708475820561304,
  -0.011685384108269973,0.01951168258705124,-0.031906212044827478,0.05323959921792349,-0.099534583629436915,0.31606293622138282],HBC=0.49999539684182204;
 const PAR=[['morph',0,100,0],['det',0,100,40],['rip',0,100,25],['ten',0,100,50],['damp',0,100,40],['push',0,100,50],['press',0,100,0],['rain',0,100,0],
  ['size',0,100,55],['cx',-100,100,25],['cy',-100,100,-15],['tilt',-180,180,0],['sq',0,100,0],['chaos',0,100,40],['drift',0,100,0],
  ['cut',20,20000,9000],['res',0,100,15],['ktrk',0,100,50],['fenv',-100,100,0],['drive',0,100,0],
  ['att',0,5000,6],['dec',1,10000,600],['sus',0,100,80],['rel',1,10000,500],['vsens',0,100,50],
  ['eatt',0,5000,0],['edec',1,10000,800],['esus',0,100,0],['erel',1,10000,600],['esize',-100,100,0],['emorph',-100,100,0],
  ['spread',0,100,40],['gain',-24,12,0],['voices',1,8,6],['glide',0,2000,0],['tune',-36,36,0],['fine',-100,100,0]];
 const clampd=(v,lo,hi)=>v<lo?lo:(v>hi?hi:v),lround=x=>x<0?-Math.round(-x):Math.round(x);
 const softLimit=(x,knee,ceil)=>{const a=Math.abs(x);if(a<=knee)return x;const room=ceil-knee,over=a-knee,y=knee+room*over/(over+room);return x<0?-y:y};
 const flush=x=>Math.abs(x)<1e-30?0:x;
 /* xorshift32: the same numbers as topo.cpp's Rng */
 class Rng{constructor(){this.s=0x9E3779B9}seed(x){this.s=(x>>>0)||0x9E3779B9}
  next(){let x=this.s;x=(x^(x<<13))>>>0;x=(x^(x>>>17))>>>0;x=(x^(x<<5))>>>0;this.s=x;return x}
  uni(){return this.next()/4294967296}white(){return this.next()/2147483648-1}}
 /* a sine table (4096 steps, read with a straight line between them: -130 dB) so the orbit costs no sin() a sample */
 const SIN=new Float64Array(kS+1);for(let i=0;i<=kS;i++)SIN[i]=Math.sin(2*kPi*i/kS);
 const sinT=c=>{c=c-Math.floor(c);const q=c*kS,i=Math.floor(q),f=q-i;return SIN[i]+(SIN[i+1]-SIN[i])*f};
 const cosT=c=>sinT(c+.25);
 /* the noise landscapes' waves: whole-number spatial frequencies (so the landscape wraps round without a seam) and phases, from the
    generator seeded once */
 const NZ=(()=>{const r=new Rng();r.seed(0x70906A11);const o=[];for(let n=0;n<24;n++){let fx=0,fy=0;while(fx===0&&fy===0){fx=Math.floor(r.uni()*7)-3;fy=Math.floor(r.uni()*7)-3}
   o.push([fx,fy,r.uni()])}return o})();
 /* one landscape, kT x kT heights over x, y in [-1, 1) (the edges wrap round), mean 0, the highest point 1. d = Detail 0..1 */
 function terrain(type,d,T){const PI=kPi;let mx=0,sum=0;
  for(let j=0;j<kT;j++){const y=-1+2*j/kT,Y=PI*y;for(let i=0;i<kT;i++){const x=-1+2*i/kT,X=PI*x;let z=0;
   if(type===0)z=Math.cos(X)*Math.cos(Y)+d*(.5*Math.cos(2*X)*Math.cos(3*Y)+.3*Math.sin(3*X+2*Y));
   else if(type===1)z=Math.sin(X+Y)+d*(.5*Math.sin(3*X-Y)+.25*Math.sin(5*X+2*Y));
   else if(type===2){const s=Math.sin(X+2*Y),s2=Math.sin(3*X-Y);z=1-2*Math.sqrt(s*s+.01)+d*(.6-1.2*Math.sqrt(s2*s2+.01))}
   else if(type===3){const r=Math.sqrt((2-Math.cos(X)-Math.cos(Y))/4),q=(r-.55)/.12;z=Math.cos(PI*(1+3*d)*r)-.6*Math.exp(-q*q)}
   else if(type===4)z=.5*(Math.cos(X)-Math.cos(Y))+d*.4*Math.cos(2*X)*Math.cos(2*Y);
   else if(type===5)z=Math.sin(X+.9*Math.sin(Y))+d*.4*Math.sin(3*X+1.5*Math.cos(2*Y));
   else if(type===6){const h=Math.cos(X)*Math.cos(Y)+.5*Math.cos(2*X+Y);z=Math.tanh((1.5+6*d)*h)}
   else if(type===7){const b=.5+.5*Math.cos(Y);for(let k=1;k<=8;k++)z+=Math.sin(k*X)/k*(k===1?1:Math.pow(d,.5*(k-1))*b)}
   else if(type===8){for(let n=0;n<24;n++){const q=NZ[n],fx=n<12?q[0]:2*q[0],fy=n<12?q[1]:2*q[1],a=(n<12?1:d)/Math.sqrt(fx*fx+fy*fy);z+=a*Math.cos(fx*X+fy*Y+2*PI*q[2])}}
   else{const g=.3+.45*d;let a=1,m=1;for(let o=0;o<5;o++){for(let n=0;n<3;n++){const q=NZ[o*3+n];z+=a*Math.cos(m*(q[0]*X+q[1]*Y)+2*PI*q[2])}a*=g;m*=2}}
   T[j*kT+i]=z;sum+=z}}
  const mean=sum/(kT*kT);for(let k=0;k<kT*kT;k++){T[k]-=mean;const a=Math.abs(T[k]);if(a>mx)mx=a}
  const s=mx>1e-12?1/mx:1;for(let k=0;k<kT*kT;k++)T[k]*=s}
 /* the orbit's point at phase ph (cycles) for the drawn shapes; the Attractor is the voice's own state */
 function orbit(shape,a,b,sq,ph,o){
  if(shape===0){o[0]=cosT(ph);o[1]=sinT(ph)*(1-.95*sq)}
  else if(shape===1){o[0]=sinT(a*ph+.25);o[1]=sinT(b*ph)}
  else if(shape===2){const r=cosT(a*ph);o[0]=r*cosT(ph);o[1]=r*sinT(ph)}
  else{const k=a+b;o[0]=.62*cosT(ph)+.38*cosT(k*ph);o[1]=.62*sinT(ph)-.38*sinT(k*ph)}}
 /* Catmull-Rom weights */
 function cw(f,w){w[0]=((-.5*f+1)*f-.5)*f;w[1]=((1.5*f-2.5)*f)*f+1;w[2]=((-1.5*f+2)*f+.5)*f;w[3]=((.5*f-.5)*f)*f}
 class Voice{constructor(){this.on=false;this.held=false;this.note=60;this.born=0;this.vel=1;this.amp=1;this.fGo=261.6;this.fNow=261.6;this.fade=0;this.fadeN=1;
   this.ph=0;this.ax=0;this.ay=0;this.az=0;this.aSt=0;this.aE=0;this.mSt=0;this.mE=0;this.hz=0;this.ic1=0;this.ic2=0;this.a1=0;this.a2=0;this.a3=0;this.k=2;
   this.dx=0;this.dy=0;this.tx=0;this.ty=0;this.dN=0;this.pl=1;this.pr=1;this.slot=0;this.x=0;this.y=0;this.m=0;this.S=0;this.fc=0;
   this.trX=new Float64Array(kTr);this.trY=new Float64Array(kTr);this.trI=0;this.trN=0;this.trS=1}}
 class Engine{
  constructor(sr){this.sr=sr;this.vals={};for(const q of PAR)this.vals[q[0]]=q[3];this.taA=0;this.tbA=3;this.shA=0;this.raA=3;this.fmA=0;this.vmA=0;this.qA=0;
   this.TA=new Float64Array(kT*kT);this.TB=new Float64Array(kT*kT);this.U=[new Float64Array(kR*kR),new Float64Array(kR*kR),new Float64Array(kR*kR)];
   this.hbL=new Float64Array(kHR);this.hbR=new Float64Array(kHR);this.wx=new Float64Array(4);this.wy=new Float64Array(4);this.oo=new Float64Array(2);
   this.v=[];for(let i=0;i<kV;i++)this.v.push(new Voice());this.drV=new Float32Array(kDrN);this.rng=new Rng();this.stk=new Int32Array(kStk);this.reset()}
  reset(){for(let i=0;i<kV;i++){this.v[i]=new Voice();this.v[i].slot=i}this.dcL=this.dcR=0;this.rng.seed(0x70906AF1);this.count=0;this.blk=0;this.dirty=true;this.nStk=0;this.repN=0;
   this.pm=1;this.pmU=1;this.had=0;this.drSeq=0;this.u0=0;this.u1=1;this.u2=2;for(let k=0;k<3;k++)this.U[k].fill(0);this.hbL.fill(0);this.hbR.fill(0);this.hbW=0;
   this.tKey='';this.tAge=1e9;this.readAll();this.terrains()}
  /* the project's settings: numbers clamped to the knob's range, switches by name */
  set(P){if(!P)return;for(const q of PAR){const x=P[q[0]];if(typeof x==='number'&&Number.isFinite(x))this.vals[q[0]]=clampd(x,q[1],q[2]);else if(typeof x==='boolean')this.vals[q[0]]=clampd(x?1:0,q[1],q[2])}
   const S=(k,L)=>{const x=P[k];if(typeof x==='string')return L.indexOf(x);if(typeof x==='number'&&Number.isFinite(x))return clampd(Math.floor(x),0,L.length-1);return-1};
   let i;if((i=S('ta',TERR))>=0)this.taA=i;if((i=S('tb',TERR))>=0)this.tbA=i;if((i=S('oshape',SHAPES))>=0)this.shA=i;if((i=S('ratio',RATIOS))>=0)this.raA=i;
   if((i=S('fmode',FMODES))>=0)this.fmA=i;if((i=S('vmode',VMODES))>=0)this.vmA=i;if((i=S('hifi',QUAL))>=0)this.qA=i;this.dirty=true}
  p(k){return this.vals[k]}
  readAll(){const p=k=>this.vals[k];
   this.ta=this.taA;this.tb=this.tbA;this.sh=this.shA;this.ra=this.raA;this.fm=this.fmA;this.vm=this.vmA;this.os=this.qA?2:1;const R=this.sr*this.os;this.R=R;
   this.morph=p('morph')/100;this.det=p('det')/100;this.rip=p('rip')/100;this.c2=.03+.42*p('ten')/100;const dm=p('damp')/100;this.dmp=1-(.002+.15*dm*dm);
   this.push=p('push')/100;this.press=p('press')/100;const rn=p('rain')/100;this.rainP=rn*rn*40*kBlk/this.sr;
   this.size=p('size')/100;this.cx=p('cx')/100;this.cy=p('cy')/100;const tl=p('tilt')/360;this.ct=cosT(tl);this.st=sinT(tl);this.sq=p('sq')/100;
   this.chaos=p('chaos')/100;this.rc=2.3+3.9*this.chaos;this.rs=1/(2.6+1.6*this.rc);this.drift=p('drift')/100*.45;
   this.cut=p('cut');this.res=p('res')/100;this.ktrk=p('ktrk')/100;this.fenv=p('fenv')/100;this.drive=p('drive')/100;this.dg=1+9*this.drive;this.dgN=1/Math.tanh(this.dg);
   this.aInc=1/Math.max(1,p('att')*1e-3*R);this.aDc=Math.exp(-4.6/Math.max(1,p('dec')*1e-3*R));this.aSus=p('sus')/100;this.aRc=Math.exp(-4.6/Math.max(1,p('rel')*1e-3*R));
   this.eInc=1/Math.max(1,p('eatt')*1e-3*R);this.eDc=Math.exp(-4.6/Math.max(1,p('edec')*1e-3*R));this.eSus=p('esus')/100;this.eRc=Math.exp(-4.6/Math.max(1,p('erel')*1e-3*R));
   this.esize=p('esize')/100;this.emorph=p('emorph')/100;this.vsens=p('vsens')/100;
   this.spread=p('spread')/100;this.gain=Math.pow(10,p('gain')/20);this.glideMs=p('glide');this.tune=p('tune');this.fine=p('fine');this.aDC=1-Math.exp(-2*kPi*8/R)}
  noteHz(n){return 440*Math.pow(2,(n-69+this.tune+this.fine/100)/12)}
  /* the two landscapes: built again when Terrain A / B or Detail changed, at most every 16 blocks while Detail moves */
  terrains(){const key=this.ta+':'+this.tb+':'+this.det;if(key===this.tKey)return;if(this.tKey!==''&&this.tAge<16)return;this.tKey=key;this.tAge=0;terrain(this.ta,this.det,this.TA);terrain(this.tb,this.det,this.TB)}
  /* the filter's coefficients from the voice's cutoff now (block rate) */
  coef(v){const R=this.R;let fc=this.cut*Math.pow(2,(v.note-60)/12*this.ktrk)*Math.pow(2,this.fenv*v.mE*7);fc=clampd(fc,16,.45*R);v.fc=fc;
   const g=Math.tan(kPi*fc/R),k=2-1.96*this.res;v.k=k;v.a1=1/(1+g*(g+k));v.a2=g*v.a1;v.a3=g*v.a2}
  start(v,note,vel,from,keep){v.on=true;v.held=true;v.note=note;v.vel=vel;v.born=this.count;v.fade=0;
   v.amp=1-this.vsens+this.vsens*vel;v.fGo=this.noteHz(note);v.fNow=(this.glideMs>0&&from>0)?from:v.fGo;
   if(!keep){v.ph=0;v.ax=-1;v.ay=-3;v.az=0;v.aE=0;v.mE=0;v.hz=0;v.ic1=v.ic2=0;v.trN=0;v.trI=0;v.dN=0;v.dx=v.dy=v.tx=v.ty=0}
   v.aSt=0;v.mSt=0;v.inc=v.fNow*this.pm/this.R;v.trS=1;
   const sp=this.spread*(v.slot%2?1:-1)*(.3+.7*(v.slot>>1)/3),a=(sp+1)*kPi/4;v.pl=Math.cos(a)*Math.SQRT2;v.pr=Math.sin(a)*Math.SQRT2;
   this.coef(v);
   /* pressing a note pushes the surface where its orbit flies */
   if(this.push>0)this.splat(this.cx,this.cy,this.push*(.4+.6*vel)*1.2)}
  release(v){v.held=false;v.aSt=2;v.mSt=2}
  /* a push into the ripple surface at x, y: a soft 3 x 3 dent */
  splat(x,y,a){const ui=Math.floor((x+1)*kR/2+.5),uj=Math.floor((y+1)*kR/2+.5),U=this.U[this.u1];
   for(let dj=-1;dj<=1;dj++)for(let di=-1;di<=1;di++){const w=(di===0?1:.5)*(dj===0?1:.5);U[((uj+dj)&kRM)*kR+((ui+di)&kRM)]+=a*w}}
  noteOn(pitch,vel){this.update();if(!(vel>0)){this.noteOff(pitch);return}
   if(this.vm>0){let j=0;for(let i=0;i<this.nStk;i++)if(this.stk[i]!==pitch)this.stk[j++]=this.stk[i];this.nStk=j;if(this.nStk>=kStk){for(let i=1;i<kStk;i++)this.stk[i-1]=this.stk[i];this.nStk=kStk-1}this.stk[this.nStk++]=pitch;
    const v=this.v[0];for(let i=1;i<kV;i++)if(this.v[i].on){const u=this.v[i];u.held=false;u.fade=u.fadeN=Math.max(1,Math.trunc(.003*this.R))}
    if(v.on&&v.fade===0&&this.vm===2&&v.held){v.note=pitch;v.fGo=this.noteHz(pitch);if(this.glideMs<=0)v.fNow=v.fGo;return}
    this.start(v,pitch,vel,v.on?v.fNow:-1,v.on&&v.fade===0);return}
   const poly=lround(clampd(this.p('voices'),1,8));let live=0,slot=null;
   for(const v of this.v)if(v.on&&v.fade===0)live++;
   let from=-1,nb=-1;for(const v of this.v)if(v.on&&v.born>nb){nb=v.born;from=v.fNow}
   if(live>=poly){let old=null;for(const v of this.v)if(v.on&&v.fade===0&&(!old||v.born<old.born))old=v;if(old)old.fade=old.fadeN=Math.max(1,Math.trunc(.003*this.R))}
   for(const v of this.v)if(!v.on){slot=v;break}
   if(!slot)for(const v of this.v)if(!slot||(v.fade>0&&(slot.fade===0||v.fade<slot.fade)))slot=v;
   this.start(slot,pitch,vel,from,false)}
  noteOff(pitch){this.update();
   if(this.vm>0){let j=0;for(let i=0;i<this.nStk;i++)if(this.stk[i]!==pitch)this.stk[j++]=this.stk[i];this.nStk=j;const v=this.v[0];
    if(v.on&&v.held&&v.note===pitch){if(this.nStk>0){const n=this.stk[this.nStk-1];v.note=n;v.fGo=this.noteHz(n);if(this.glideMs<=0)v.fNow=v.fGo}else this.release(v)}return}
   for(const v of this.v)if(v.on&&v.held&&v.note===pitch)this.release(v)}
  allOff(){this.nStk=0;for(const v of this.v)if(v.on){v.held=false;v.fade=v.fadeN=Math.max(1,Math.trunc(.003*this.R))}}
  update(){if(!this.dirty)return;this.dirty=false;const oR=this.R;this.readAll();
   for(const v of this.v)if(v.on){if(this.R!==oR&&v.fade>0)v.fade=v.fadeN=1;this.coef(v)}}
  voices(){let n=0;for(const v of this.v)if(v.on)n++;return n}
  quiet(){}
  blockStart(){this.update();this.tAge++;this.terrains();
   /* 421Thalamus: pm = the pitch wheel and vibrato (Instrument::pitchMod); the web engine has none, 1 */
   const gk=this.glideMs>0?1-Math.exp(-kBlk/(this.glideMs*1e-3*this.sr/3)):1;let any=0;
   for(const v of this.v)if(v.on){any=1;
    if(v.fNow!==v.fGo){v.fNow=Math.exp(Math.log(v.fNow)+gk*(Math.log(v.fGo)-Math.log(v.fNow)));if(Math.abs(v.fNow/v.fGo-1)<1e-6)v.fNow=v.fGo}
    v.inc=v.fNow*this.pm/this.R;
    /* drift: the orbit's centre wanders to a new random place about twice a second */
    if(this.drift>0){if(--v.dN<=0){v.dN=lround(this.sr*.5/kBlk);v.tx=this.rng.white()*this.drift;v.ty=this.rng.white()*this.drift}v.dx+=.05*(v.tx-v.dx);v.dy+=.05*(v.ty-v.dy)}
    /* Press: a held note keeps pushing the surface where its orbit is */
    if(this.press>0&&v.held)this.splat(v.x,v.y,this.press*.06*v.aE);
    this.coef(v)}
   this.pmU=this.pm;
   /* the ripple surface: one step of the wave equation a block (it only moves while something sounds) */
   if(any&&this.rip>0){if(this.rainP>0&&this.rng.uni()<this.rainP){const x=this.rng.white(),y=this.rng.white(),a=(.4+.6*this.rng.uni())*(this.rng.uni()<.5?-1:1);this.splat(x,y,a)}
    const A=this.U[this.u0],B=this.U[this.u1],C=this.U[this.u2],c2=this.c2,dm=this.dmp;
    for(let j=0;j<kR;j++){const r=j*kR,ru=((j+1)&kRM)*kR,rd=((j-1)&kRM)*kR;for(let i=0;i<kR;i++){const b=B[r+i],lap=B[ru+i]+B[rd+i]+B[r+((i+1)&kRM)]+B[r+((i-1)&kRM)]-4*b;
     let u=b+(b-A[r+i])*dm+c2*lap;if(u>3)u=3;else if(u<-3)u=-3;else if(u<1e-30&&u>-1e-30)u=0;C[r+i]=u}}
    const t=this.u0;this.u0=this.u1;this.u1=this.u2;this.u2=t}}
  /* the height of the landscape (and its ripples) under x, y; bf: where in the block (the ripples glide from the last step to this one) */
  height(v,x,y,bf){const wx=this.wx,wy=this.wy;
   let u=(x+1)*kT/2,w=(y+1)*kT/2;const i0=Math.floor(u),j0=Math.floor(w);cw(u-i0,wx);cw(w-j0,wy);const m=v.m;let ha=0,hb=0;
   for(let b=0;b<4;b++){const r=((j0-1+b)&kTM)*kT;let sa=0,sb=0;for(let a=0;a<4;a++){const c=r+((i0-1+a)&kTM);if(m<1)sa+=wx[a]*this.TA[c];if(m>0)sb+=wx[a]*this.TB[c]}ha+=wy[b]*sa;hb+=wy[b]*sb}
   let h=ha*(1-m)+hb*m;
   if(this.rip>0){u=(x+1)*kR/2;w=(y+1)*kR/2;const k0=Math.floor(u),l0=Math.floor(w),fu=u-k0,fw=w-l0,P=this.U[this.u0],Q=this.U[this.u1];
    const a=(l0&kRM)*kR,b=((l0+1)&kRM)*kR,c0=k0&kRM,c1=(k0+1)&kRM,w00=(1-fu)*(1-fw),w10=fu*(1-fw),w01=(1-fu)*fw,w11=fu*fw;
    const r0=w00*P[a+c0]+w10*P[a+c1]+w01*P[b+c0]+w11*P[b+c1],r1=w00*Q[a+c0]+w10*Q[a+c1]+w01*Q[b+c0]+w11*Q[b+c1];
    h+=this.rip*.6*(r0+(r1-r0)*bf)}
   return h}
  /* one voice, one sample at the inner rate */
  tick(v,bf){
   if(v.aSt===0){v.aE+=this.aInc;if(v.aE>=1){v.aE=1;v.aSt=1}}else if(v.aSt===1)v.aE=this.aSus+(v.aE-this.aSus)*this.aDc;else{v.aE*=this.aRc;if(v.aE<1e-5){v.aE=0;v.on=false;return 0}}
   if(v.mSt===0){v.mE+=this.eInc;if(v.mE>=1){v.mE=1;v.mSt=1}}else if(v.mSt===1)v.mE=this.eSus+(v.mE-this.eSus)*this.eDc;else v.mE*=this.eRc;
   let ox,oy;
   if(this.sh===4){/* the step is rounded to 2^-40 so a last-bit difference of the maths libraries never grows in the chaos */const h=Math.floor(v.inc*2*kPi*.91*1099511627776+.5)/1099511627776,c=this.rc,ax=v.ax,ay=v.ay,az=v.az;
    const k1x=-ay-az,k1y=ax+.2*ay,k1z=.2+az*(ax-c),mx=ax+.5*h*k1x,my=ay+.5*h*k1y,mz=az+.5*h*k1z;
    const k2x=-my-mz,k2y=mx+.2*my,k2z=.2+mz*(mx-c);v.ax=ax+h*k2x;v.ay=ay+h*k2y;v.az=az+h*k2z;
    if(!(Math.abs(v.ax)+Math.abs(v.ay)+Math.abs(v.az)<1e3)){v.ax=-1;v.ay=-3;v.az=0}
    ox=v.ax*this.rs;oy=v.ay*this.rs}
   else{v.ph+=v.inc;if(v.ph>=1)v.ph-=1;orbit(this.sh,RA[this.ra],RB[this.ra],this.sq,v.ph,this.oo);ox=this.oo[0];oy=this.oo[1]}
   let S=this.size*(1+this.esize*v.mE);if(S<0)S=0;else if(S>1.5)S=1.5;
   const x=this.cx+v.dx+S*(ox*this.ct-oy*this.st),y=this.cy+v.dy+S*(ox*this.st+oy*this.ct);v.x=x;v.y=y;v.S=S;
   let m=this.morph+this.emorph*v.mE;if(m<0)m=0;else if(m>1)m=1;v.m=m;
   if(--v.trS<=0){v.trX[v.trI]=x;v.trY[v.trI]=y;v.trI=(v.trI+1)%kTr;if(v.trN<kTr)v.trN++;v.trS=Math.max(1,Math.floor(this.R/(v.fNow*kTr)*(this.sh===4?3:1)))}
   let s=this.height(v,x,y,bf);
   v.hz+=this.aDC*(s-v.hz);s-=v.hz;
   if(this.drive>0)s=Math.tanh(s*this.dg)*this.dgN;
   if(this.fm<3){const v3=s-v.ic2,v1=v.a1*v.ic1+v.a2*v3,v2=v.ic2+v.a2*v.ic1+v.a3*v3;v.ic1=2*v1-v.ic1;v.ic2=2*v2-v.ic2;
    s=this.fm===0?v2:(this.fm===1?v1*v.k:s-v.k*v1-v2)}
   let g=v.aE*v.amp*.32;
   if(v.fade>0){g*=v.fade/v.fadeN;if(--v.fade===0){v.on=false;return 0}}
   return s*g}
  /* writes n frames into L, R from frame at */
  render(L,R,n,_x,at){for(let i=0;i<n;i++){if(this.blk===0)this.blockStart();
    let l=0,r=0;
    for(let q=0;q<this.os;q++){const bf=(this.blk*this.os+q)/(kBlk*this.os);let a=0,b=0;
     for(let k=0;k<kV;k++){const v=this.v[k];if(!v.on)continue;const s=this.tick(v,bf);a+=v.pl*s;b+=v.pr*s}
     if(this.os===1){l=a;r=b}else{this.hbL[this.hbW]=a;this.hbR[this.hbW]=b;this.hbW=(this.hbW+1)&kHRM}}
    if(this.os===2){const w=this.hbW-1;l=HBC*this.hbL[(w-23)&kHRM];r=HBC*this.hbR[(w-23)&kHRM];
     for(let k=0;k<12;k++){const a=(w-2*k)&kHRM,b=(w-46+2*k)&kHRM;l+=HB[k]*(this.hbL[a]+this.hbL[b]);r+=HB[k]*(this.hbR[a]+this.hbR[b])}}
    l*=this.gain;r*=this.gain;this.dcL+=.0005*(l-this.dcL);this.dcR+=.0005*(r-this.dcR);let yl=l-this.dcL,yr=r-this.dcR;
    if(!Number.isFinite(yl)||!Number.isFinite(yr)){this.emergency();yl=yr=0}
    L[at+i]=softLimit(yl,.9,1);R[at+i]=softLimit(yr,.9,1);this.count++;
    if(++this.blk===kBlk){this.blk=0;this.blockEnd()}}}
  blockEnd(){for(const v of this.v)if(v.on){v.ic1=flush(v.ic1);v.ic2=flush(v.ic2);v.hz=flush(v.hz)}
   this.repN+=kBlk;if(this.repN>=this.sr/30){this.repN=0;const n=this.voices();if(n||this.had){this.had=n?1:0;this.report()}}}
  report(){let nv=null,n=0;for(const v of this.v)if(v.on){n++;if(!nv||v.born>nv.born)nv=v}
   const d=this.drV;d.fill(0);d[0]=n;d[1]=nv?nv.fNow:0;d[2]=nv?nv.aE:0;d[3]=nv?nv.mE:0;d[4]=this.ta;d[5]=this.tb;d[6]=this.sh;d[7]=nv?nv.m:this.morph;
   if(nv){for(let k=0;k<kTr;k++){const j=(nv.trI+k)%kTr,ok=k>=kTr-nv.trN;d[8+2*k]=ok?nv.trX[j]:nv.x;d[9+2*k]=ok?nv.trY[j]:nv.y}d[40]=nv.x;d[41]=nv.y;d[42]=nv.S;d[63]=nv.fc}
   const U=this.U[this.u1];for(let j=0;j<4;j++)for(let i=0;i<5;i++)d[43+j*5+i]=U[Math.floor((j+.5)*kR/4)*kR+Math.floor((i+.5)*kR/5)];
   this.drSeq++}
  emergency(){for(const v of this.v){v.ic1=v.ic2=0;v.hz=0;v.ax=-1;v.ay=-3;v.az=0}for(let k=0;k<3;k++)this.U[k].fill(0);this.hbL.fill(0);this.hbR.fill(0);this.dcL=this.dcR=0}}
 return{Engine,PAR,TERR,SHAPES,RATIOS,RA,RB,FMODES,VMODES,QUAL,terrain,orbit,kT,kR}}
/* end tpgCore */
