/* ===== task GDB (Ilja, 14 Dec 2026: "Yes, build those as well"): two new devices for gluing and drums =====
   Glue Compressor ('glue'): a bus compressor in the classic console style. Ratio 2, 4 or 10; attack 0.1 to 30 ms; release 0.1 to 1.2 s or
   Auto (two stages: a fast one after short peaks, a slow one after long squeezing); a high-pass on what it listens to (Detector, 20 Hz = off),
   Range (the most it may turn down), Make-up, Mix (parallel) and a soft clip on the output. Feed-forward, stereo linked, soft knee, no look-ahead
   (no latency).
   Drum Bus ('dbus'): drive, crunch, damp, transients and a tuned low boom in one device, with an optional fixed compressor in front.
   Both: one AudioWorklet processor each in the web engine (gdbGlueCore / gdbBusCore, plain arithmetic, the same code runs on the main thread
   for tests) and the same design in 421Thalamus (native/engine/core/dev_gdb.h), close in sound, not bit for bit (streamline N1). No other
   device changes, so every existing sound stays as it was.
   CPU rules (docs/perf/cpu-rules.md): no loop, timer, canvas or light of their own. The pictures are drawn by the shared device display loop
   (VIZX) and read the reports the processors post (about 47 a second); 421Thalamus feeds the same reports through the meter line ("dr").
   A silent input costs nearly nothing (the processors write zeros). UI.gdbTabs=false shows the plain parameter list instead of the tabs.
   Layout (Ilja's device standard, 9 Dec): picture on the left, parameters on the right in tabs, presets at the top of the parameter side. ===== */
const GDB={ver:1,st:new Map(),
  tabs:{glue:[['comp','Glue',['thr','ratio','att','rel','range'],'Threshold, ratio, attack, release and range'],['det','Detector',['hpf'],'What the compressor listens to'],['out','Output',['makeup','mix','clip'],'Make-up, parallel mix and the soft clip']],
    dbus:[['drv','Drive',['drive','shape','crunch','damp'],'Drive, its shape, crunch on the highs and damping'],['trn','Transients',['trans','comp'],'Transients and the fixed compressor'],['boom','Boom',['boom','freq','decay'],'The tuned low boom'],['out','Output',['out','mix'],'Output level and dry/wet']]}};
/* ---------- the DSP (runs in the worklet; the main thread can run it too) ---------- */
function gdbGlueCore(){
  const LOG20=8.685889638065035,EXP20=0.11512925464970229,TAU=6.283185307179586;
  const num=(v,d)=>{v=+v;return v===v&&v!==Infinity&&v!==-Infinity?v:d},cl=(v,a,b)=>v<a?a:v>b?b:v;
  /* reduction in dB (>= 0) for a level x dB: soft knee W dB around threshold T, ratio R */
  function red(x,T,R,W){const d=x-T,ir=1/R-1;if(2*d<-W)return 0;if(2*d<=W){const t=d+W*0.5;return -ir*t*t/(2*W)}return -ir*d}
  /* the output's soft clip: straight up to 0.7, then a tanh knee to 1.0 */
  function sclip(v){const a=v<0?-v:v;if(a<=0.7)return v;const s=0.7+0.3*Math.tanh((a-0.7)/0.3);return v<0?-s:s}
  class Engine{
    constructor(sr){this.sr=sr;this.yF=0;this.yS=0;this.z=new Float64Array(8);this.mkS=0;this.mixS=1;this.sm=1-Math.exp(-1/(0.02*sr));this.first=true;
      this.mg=0;this.mi=0;this.mo=0;this.cnt=0;this.set({});this.first=true}
    set(p){const sr=this.sr;this.T=cl(num(p.thr,-10),-60,0);this.R=cl(num(p.ratio,4),1,20);this.W=6;
      const at=cl(num(p.att,10),0.05,200);this.aA=Math.exp(-3/(at*0.001*sr));
      const rl=+p.rel;this.auto=!(rl>0);this.aR=Math.exp(-3/((this.auto?0.1:cl(rl,0.02,5))*sr));this.aSA=Math.exp(-3/(0.4*sr));this.aSR=Math.exp(-3/(1.6*sr));
      this.mk=cl(num(p.makeup,0),-24,36);this.rg=cl(num(p.range,24),0,60);this.mix=cl(num(p.mix,100)/100,0,1);this.clip=p.clip===true||p.clip==='true'||p.clip===1;
      const hz=num(p.hpf,20);this.hp=hz>20.5;if(this.hp){const f=Math.min(hz,sr*0.45),w=TAU*f/sr,c=Math.cos(w),al=Math.sin(w)/(2*0.7071067811865476),a0=1+al;
        this.b0=(1+c)/2/a0;this.b1=-(1+c)/a0;this.b2=this.b0;this.a1=-2*c/a0;this.a2=(1-al)/a0}
      if(this.first){this.first=false;this.mkS=this.mk;this.mixS=this.mix}}
    /* one block; inR may equal inL (mono) */
    block(inL,inR,oL,oR,n){let pk=0;for(let i=0;i<n;i++){const a=inL[i]<0?-inL[i]:inL[i],b=inR[i]<0?-inR[i]:inR[i];if(a>pk)pk=a;if(b>pk)pk=b}
      if(pk===0&&this.yF<1e-6&&this.yS<1e-6){for(let i=0;i<n;i++){oL[i]=0;oR[i]=0}this.yF=0;this.yS=0;this.z.fill(0);this.mkS=this.mk;this.mixS=this.mix;this.cnt+=n;return}
      const z=this.z,T=this.T,R=this.R,W=this.W,rg=this.rg,aA=this.aA,aR=this.aR,aSA=this.aSA,aSR=this.aSR,auto=this.auto,hp=this.hp,sm=this.sm,mk=this.mk,mx=this.mix,clip=this.clip,
        b0=this.b0,b1=this.b1,b2=this.b2,a1=this.a1,a2=this.a2;
      let yF=this.yF,yS=this.yS,mkS=this.mkS,mixS=this.mixS,mg=this.mg,mo=this.mo;
      for(let i=0;i<n;i++){const xl=inL[i],xr=inR[i];let sl=xl,sr=xr;
        if(hp){sl=b0*xl+b1*z[0]+b2*z[1]-a1*z[2]-a2*z[3];z[1]=z[0];z[0]=xl;z[3]=z[2];z[2]=sl;sr=b0*xr+b1*z[4]+b2*z[5]-a1*z[6]-a2*z[7];z[5]=z[4];z[4]=xr;z[7]=z[6];z[6]=sr}
        const al=sl<0?-sl:sl,ar=sr<0?-sr:sr,a=al>ar?al:ar,L=a>1e-9?LOG20*Math.log(a):-180;let g=red(L,T,R,W);if(g>rg)g=rg;
        yF=g>yF?aA*yF+(1-aA)*g:aR*yF+(1-aR)*g;let y=yF;
        if(auto){yS=yF>yS?aSA*yS+(1-aSA)*yF:aSR*yS+(1-aSR)*yF;if(yS>y)y=yS}
        if(y>mg)mg=y;mkS+=sm*(mk-mkS);mixS+=sm*(mx-mixS);
        const gl=Math.exp((mkS-y)*EXP20),k=1+mixS*(gl-1);let l=xl*k,r=xr*k;if(clip){l=sclip(l);r=sclip(r)}
        oL[i]=l;oR[i]=r;const ol=l<0?-l:l,or=r<0?-r:r;if(ol>mo)mo=ol;if(or>mo)mo=or}
      for(let j=0;j<8;j++)if(z[j]<1e-30&&z[j]>-1e-30)z[j]=0;
      this.yF=yF<1e-30?0:yF;this.yS=yS<1e-30?0:yS;this.mkS=mkS;this.mixS=mixS;this.mg=mg;this.mo=mo;if(pk>this.mi)this.mi=pk;this.cnt+=n}
    /* since the last report: the deepest reduction (dB, <= 0), input and output peaks (linear) */
    report(){const r={gr:-this.mg,i:this.mi,o:this.mo};this.mg=0;this.mi=0;this.mo=0;this.cnt=0;return r}}
  return{v:1,Engine,red,sclip}}
function gdbBusCore(){
  const LOG20=8.685889638065035,EXP20=0.11512925464970229,TAU=6.283185307179586;
  const num=(v,d)=>{v=+v;return v===v&&v!==Infinity&&v!==-Infinity?v:d},cl=(v,a,b)=>v<a?a:v>b?b:v;
  function red(x,T,R,W){const d=x-T,ir=1/R-1;if(2*d<-W)return 0;if(2*d<=W){const t=d+W*0.5;return -ir*t*t/(2*W)}return -ir*d}
  /* the three drive shapes: soft (tanh), medium (asymmetric tanh: even harmonics), hard (a smooth clip) */
  function sh(s,u){if(s===2)return u/Math.sqrt(Math.sqrt(Math.sqrt(1+u*u*u*u*u*u*u*u)));if(s===1)return Math.tanh(u+0.25)-0.24491866240370913;return Math.tanh(u)}
  class Engine{
    constructor(sr){this.sr=sr;this.first=true;this.s=new Float64Array(24);this.cy=0;this.f=0;this.sl=0;this.tg=0;this.dS=0;this.outS=1;this.mixS=1;this.bS=0;
      this.sm=1-Math.exp(-1/(0.02*sr));this.mi=0;this.mo=0;this.mb=0;this.tlo=0;this.thi=0;this.mg=0;this.set({});this.first=true}
    set(p){const sr=this.sr;this.d=cl(num(p.drive,20)/100,0,1);this.shape=p.shape==='hard'?2:p.shape==='medium'?1:0;
      this.c=cl(num(p.crunch,0)/100,0,1);this.cA=1-Math.exp(-TAU*1500/sr);this.cg=1+30*this.c;this.cn=Math.pow(this.cg,-0.7);
      const dh=num(p.damp,20000);this.dOn=dh<19900;if(this.dOn){const f=Math.min(cl(dh,200,20000),sr*0.45),w=TAU*f/sr,c=Math.cos(w),al=Math.sin(w)/(2*0.7071067811865476),a0=1+al;
        this.lb0=(1-c)/2/a0;this.lb1=(1-c)/a0;this.lb2=this.lb0;this.la1=-2*c/a0;this.la2=(1-al)/a0}
      this.T=cl(num(p.trans,0)/100,-1,1);this.fA=Math.exp(-1/(0.0005*sr));this.fR=Math.exp(-1/(0.02*sr));this.sA=Math.exp(-1/(0.015*sr));this.sR=Math.exp(-1/(0.15*sr));this.gc=1-Math.exp(-1/(0.001*sr));
      this.b=cl(num(p.boom,0)/100,0,1);const f0=cl(num(p.freq,60),30,150),dc=cl(num(p.decay,40)/100,0,1),Q=2+dc*dc*80,w=TAU*f0/sr,al=Math.sin(w)/(2*Q),a0=1+al;this.bq=1.5+0.1*Q;
      this.bb0=al/a0;this.bb2=-al/a0;this.ba1=-2*Math.cos(w)/a0;this.ba2=(1-al)/a0;this.bl=1-Math.exp(-TAU*2*f0/sr);
      this.comp=p.comp===true||p.comp==='true'||p.comp===1;this.cAt=Math.exp(-3/(0.003*sr));this.cRl=Math.exp(-3/(0.12*sr));
      this.out=Math.exp(cl(num(p.out,0),-24,24)*EXP20);this.mix=cl(num(p.mix,100)/100,0,1);this.dcR=Math.exp(-TAU*8/sr);
      if(this.first){this.first=false;this.dS=this.d;this.outS=this.out;this.mixS=this.mix;this.bS=this.b}}
    block(inL,inR,oL,oR,n){let pk=0;for(let i=0;i<n;i++){const a=inL[i]<0?-inL[i]:inL[i],b=inR[i]<0?-inR[i]:inR[i];if(a>pk)pk=a;if(b>pk)pk=b}
      const s=this.s;let ring=0;for(let j=16;j<20;j++){const v=s[j]<0?-s[j]:s[j];if(v>ring)ring=v}
      if(pk===0&&ring<1e-7&&this.cy<1e-6&&(this.tg<1e-6&&this.tg>-1e-6)){for(let i=0;i<n;i++){oL[i]=0;oR[i]=0}s.fill(0);this.cy=0;this.f=0;this.sl=0;this.tg=0;this.dS=this.d;this.outS=this.out;this.mixS=this.mix;this.bS=this.b;return}
      /* drive glides per block (k and its level match are worked out once per block) */
      this.dS+=(this.d-this.dS)*(1-Math.pow(1-this.sm,n));if(Math.abs(this.dS-this.d)<1e-5)this.dS=this.d;
      const d=this.dS,shp=this.shape,xa=d*10>1?1:d*10,k=Math.exp(d*24*EXP20),nrm=0.25/sh(shp,k*0.25),dcOn=shp===1&&xa>0;
      const c=this.c,cA=this.cA,cg=this.cg,cn=this.cn,dOn=this.dOn,lb0=this.lb0,lb1=this.lb1,lb2=this.lb2,la1=this.la1,la2=this.la2,T=this.T,fA=this.fA,fR=this.fR,sA=this.sA,sR=this.sR,gc=this.gc,
        bOn=this.b>0||this.bS>1e-5,bq=this.bq,bb0=this.bb0,bb2=this.bb2,ba1=this.ba1,ba2=this.ba2,bl=this.bl,comp=this.comp,cAt=this.cAt,cRl=this.cRl,sm=this.sm,out=this.out,mx=this.mix,bt=this.b,dcR=this.dcR;
      let cy=this.cy,f=this.f,sl=this.sl,tg=this.tg,outS=this.outS,mixS=this.mixS,bS=this.bS,mo=this.mo,mb=this.mb,tlo=this.tlo,thi=this.thi,mg=this.mg;
      for(let i=0;i<n;i++){const xl=inL[i],xr=inR[i];let l=xl,r=xr;
        if(comp){const al=l<0?-l:l,ar=r<0?-r:r,a=al>ar?al:ar,L=a>1e-9?LOG20*Math.log(a):-180,g=red(L,-16,3,6);cy=g>cy?cAt*cy+(1-cAt)*g:cRl*cy+(1-cRl)*g;if(cy>mg)mg=cy;const gg=Math.exp((3-cy)*EXP20);l*=gg;r*=gg}
        if(xa>0){l+=xa*(sh(shp,k*l)*nrm-l);r+=xa*(sh(shp,k*r)*nrm-r);
          if(dcOn){const yl=l-s[0]+dcR*s[1];s[0]=l;s[1]=yl;l=yl;const yr=r-s[2]+dcR*s[3];s[2]=r;s[3]=yr;r=yr}}
        if(c>0){s[4]+=cA*(l-s[4]);const hl=l-s[4];l+=c*(Math.tanh(cg*hl)*cn-hl);s[5]+=cA*(r-s[5]);const hr=r-s[5];r+=c*(Math.tanh(cg*hr)*cn-hr)}
        if(dOn){const yl=lb0*l+lb1*s[6]+lb2*s[7]-la1*s[8]-la2*s[9];s[7]=s[6];s[6]=l;s[9]=s[8];s[8]=yl;l=yl;const yr=lb0*r+lb1*s[10]+lb2*s[11]-la1*s[12]-la2*s[13];s[11]=s[10];s[10]=r;s[13]=s[12];s[12]=yr;r=yr}
        if(T!==0){const al=l<0?-l:l,ar=r<0?-r:r,m=al>ar?al:ar;f=m>f?fA*f+(1-fA)*m:fR*f+(1-fR)*m;sl=m>sl?sA*sl+(1-sA)*m:sR*sl+(1-sR)*m;
          const lf=f>1e-9?LOG20*Math.log(f):-180,ls=sl>1e-9?LOG20*Math.log(sl):-180;let at=lf-ls;at=at<0?0:at>20?20:at;let q=T*(0.8*at-3);q=q>12?12:q<-12?-12:q;
          const fl=(ls+70)/10;if(fl<1)q*=fl>0?fl:0;tg+=gc*(q-tg);const gl=Math.exp(tg*EXP20);l*=gl;r*=gl;if(tg<tlo)tlo=tg;if(tg>thi)thi=tg}
        else if(tg!==0){tg+=gc*(0-tg);if(tg<1e-6&&tg>-1e-6)tg=0;const gl=Math.exp(tg*EXP20);l*=gl;r*=gl}
        if(bOn){bS+=sm*(bt-bS);const mono=(xl+xr)*0.5;s[14]+=bl*(mono-s[14]);const ex=s[14],y=bb0*ex+bb2*s[17]-ba1*s[18]-ba2*s[19];s[17]=s[16];s[16]=ex;s[19]=s[18];s[18]=y;
          const bo=Math.tanh(y*bq)*bS*0.9;l+=bo;r+=bo;const ab=bo<0?-bo:bo;if(ab>mb)mb=ab}
        outS+=sm*(out-outS);mixS+=sm*(mx-mixS);l*=outS;r*=outS;l=xl+mixS*(l-xl);r=xr+mixS*(r-xr);
        oL[i]=l;oR[i]=r;const ol=l<0?-l:l,or=r<0?-r:r;if(ol>mo)mo=ol;if(or>mo)mo=or}
      for(let j=0;j<24;j++)if(s[j]<1e-30&&s[j]>-1e-30)s[j]=0;
      this.cy=cy<1e-30?0:cy;this.f=f<1e-30?0:f;this.sl=sl<1e-30?0:sl;this.tg=tg;this.outS=outS;this.mixS=mixS;this.bS=bS<1e-30?0:bS;this.mo=mo;this.mb=mb;this.tlo=tlo;this.thi=thi;this.mg=mg;if(pk>this.mi)this.mi=pk}
    /* since the last report: input and output peaks, boom peak (linear), transient gain low and high (dB), compressor reduction (dB, <= 0) */
    report(){const r={i:this.mi,o:this.mo,b:this.mb,tl:this.tlo,th:this.thi,gr:-this.mg};this.mi=0;this.mo=0;this.mb=0;this.tlo=0;this.thi=0;this.mg=0;return r}}
  return{v:1,Engine,sh,red}}
/* the worklet processors, appended to the shared DSP kit's module */
function gdbWL(){const proc=(name,core)=>"registerProcessor('"+name+"',class extends AudioWorkletProcessor{constructor(o){super();const q=(o&&o.processorOptions)||{};this.e=new ("+core+".Engine)(sampleRate);this.e.set(q.p||{});this.t=0;"+
    "this.port.onmessage=e=>{const d=e.data||{};if(d.p)this.e.set(d.p)}}process(ins,outs){const i=ins[0]||[],o=outs[0];if(!o||!o[0])return true;const n=o[0].length,z=GDBZ.length>=n?GDBZ:(GDBZ=new Float32Array(n)),L=i[0]||z,R=i[1]||L;"+
    "this.e.block(L,R,o[0],o[1]||o[0],n);this.t+=n;if(this.t>=1024){this.t=0;this.port.postMessage(this.e.report())}return true}});\n";
  return '\n/* ===== task GDB: Glue Compressor and Drum Bus processors ===== */\nlet GDBZ=new Float32Array(128);\nconst GDBG=('+gdbGlueCore.toString()+')();\nconst GDBB=('+gdbBusCore.toString()+')();\n'+proc('al-gdb-glue','GDBG')+proc('al-gdb-bus','GDBB')}
{const _w=sndWL;sndWL=function(){return _w()+gdbWL()}}
const GDB_GLUE_P=['thr','ratio','att','rel','makeup','range','hpf','mix','clip'],GDB_BUS_P=['drive','shape','crunch','damp','trans','boom','freq','decay','comp','out','mix'];
const gdbPick=K=>p=>{const o={};for(const k of K)if(p&&p[k]!==undefined)o[k]=p[k];return o};
/* a device's node: the worklet, its last report in x.m (wk does that), a short history for the pictures */
function gdbNode(c,name,K){const x=wk(c,name);x.sp=gdbPick(K);x.H=[];x.onmsg=m=>{const H=x.H;if(H.length&&m.i===0&&m.o===0&&H[H.length-1].o===0)return;H.push(m);if(H.length>120)H.shift()};return x}
/* ---------- the pictures (drawn by the shared device display loop; numbers from x.m) ---------- */
const gdbL=()=>{const L=INS.look();return{L,bg:(LOOK.tm&&LOOK.tm.display)||'#07080c'}};
/* the needle eases toward the reading like a moving-coil meter (300 ms); state per device */
function gdbNeedle(id,v){const now=performance.now();let s=GDB.st.get(id);if(!s){s={v:0,t:now};GDB.st.set(id,s)}const dt=Math.min(.2,(now-s.t)/1000);s.t=now;s.v+=(v-s.v)*(1-Math.exp(-dt/.09));return s.v}
function gdbGlueGeo(w,h){const mw=Math.round(w*.58),cx=mw/2,cy=h-16,r=Math.max(30,Math.min(mw/2-16,h-44)),bx=mw+14,bw=Math.max(60,w-bx-10),bt=22,bh=Math.max(40,h-bt-26);return{mw,cx,cy,r,bx,bw,bt,bh}}
function gdbGlueDraw(g,w,h,f,X){const p=f.p||{},{L,bg}=gdbL(),G=gdbGlueGeo(w,h),hr=1/INS.dpr(g),m=(X&&X.m)||{},gr=Math.max(0,-(+m.gr||0)),R=+p.ratio||4,T=+p.thr||-10,rg=+p.range||24,AMB='#ffb347';
  vbg(g,w,h,bg);const v=gdbNeedle(f.id,Math.min(20,gr)),A0=Math.PI*1.16,A1=Math.PI*1.84,ang=d=>A1-(A1-A0)*Math.min(20,d)/20;
  /* the meter face: an arc from 0 (right) to 20 dB (left), ticks every 2 dB, labels every 4 */
  g.lineWidth=hr*1.5;g.strokeStyle=L.gMaj;g.beginPath();g.arc(G.cx,G.cy,G.r,A0,A1);g.stroke();g.font='7px '+L.mono;g.textAlign='center';g.textBaseline='middle';
  for(let d=0;d<=20;d+=2){const a=ang(d),c=Math.cos(a),s=Math.sin(a),l=d%4===0?7:4;g.strokeStyle=d>=12?'rgba(255,107,107,.7)':L.lab;g.beginPath();g.moveTo(G.cx+c*G.r,G.cy+s*G.r);g.lineTo(G.cx+c*(G.r-l),G.cy+s*(G.r-l));g.stroke();
    if(d%4===0){g.fillStyle=L.mut;g.fillText(String(d),G.cx+c*(G.r+9),G.cy+s*(G.r+9))}}
  g.fillStyle=L.mut;g.fillText('GAIN REDUCTION  DB',G.cx,G.cy-G.r*.42);
  /* the needle */{const a=ang(v);g.strokeStyle=AMB;g.lineWidth=1.6;g.beginPath();g.moveTo(G.cx,G.cy);g.lineTo(G.cx+Math.cos(a)*(G.r-3),G.cy+Math.sin(a)*(G.r-3));g.stroke();g.fillStyle=L.ink;g.beginPath();g.arc(G.cx,G.cy,3,0,7);g.fill()}
  g.textAlign='left';g.textBaseline='top';{const[val,u]=INS.parts(-gr,'dB',{d:1});g.font='600 11px '+L.mono;g.fillStyle=L.ink;g.fillText(val,6,5);const vw=g.measureText(val).width;g.font='8px '+L.mono;g.fillStyle=L.unit;g.fillText(u,9+vw,7)}
  /* the curve: input -40..0 dB on both axes, the threshold as a dot to drag, the input now as a small mark */
  const{bx,bw,bt,bh}=G,X0=db=>bx+(db+40)/40*bw,Y0=db=>bt+bh-(Math.max(-40,Math.min(0,db))+40)/40*bh;
  g.lineWidth=hr;g.strokeStyle=L.gMid;g.strokeRect(INS.px(g,bx),INS.px(g,bt),Math.round(bw),Math.round(bh));g.beginPath();g.moveTo(X0(-40),Y0(-40));g.lineTo(X0(0),Y0(0));g.setLineDash([2,2]);g.stroke();g.setLineDash([]);
  g.strokeStyle=AMB;g.lineWidth=1.4;g.beginPath();for(let k=0;k<=48;k++){const x=-40+k*40/48,o=x-Math.min(rg,GDBG_M.red(x,T,R,6))+(+p.makeup||0);k?g.lineTo(X0(x),Y0(o)):g.moveTo(X0(x),Y0(o))}g.stroke();
  {const i=+m.i||0,idb=i>1e-5?20*Math.log10(i):-99;if(idb>-40){const o=idb-Math.min(rg,GDBG_M.red(idb,T,R,6))+(+p.makeup||0);g.fillStyle=L.ink;g.beginPath();g.arc(X0(idb),Y0(o),2.2,0,7);g.fill()}}
  g.font='7px '+L.mono;g.fillStyle=L.lab;g.fillText('IN  OUT',bx,bt-10);
  const rl=+p.rel>0?(+p.rel>=1?(+p.rel).toFixed(1)+' S':Math.round(+p.rel*1000)+' MS'):'AUTO',hz=+p.hpf||20;
  INS.corner(g,'RATIO '+R+':1  ATK '+(+p.att||10)+' MS  REL '+rl+(hz>20.5?'  HPF '+Math.round(hz)+' HZ':'')+((p.mix??100)<100?'  MIX '+Math.round(+p.mix)+'%':'')+(p.clip?'  CLIP':''),bx,h-12)}
const GDBG_M=gdbGlueCore(),GDBB_M=gdbBusCore();
function gdbGlueHnd(p,w,h){const G=gdbGlueGeo(w,h),{bx,bw,bt,bh}=G,T=+p.thr||-10,X0=db=>bx+(db+40)/40*bw,Y0=db=>bt+bh-(db+40)/40*bh;
  return[{x:X0(T),y:Y0(T+(+p.makeup||0)),c:'#ffb347',l:'Threshold',v:Math.round(T*10)/10+' dB',drag:(x)=>{p.thr=clamp(Math.round(((x-bx)/bw*40-40)*2)/2,-40,0)}}]}
function gdbBusGeo(w,h){const sq=Math.max(50,Math.min(h-36,w*.36)),sx=8,sy=20,bxs=sx+sq+18,bw=Math.max(60,w-bxs-10);return{sq,sx,sy,bxs,bw,by:20,bh:h-46}}
function gdbBusDraw(g,w,h,f,X){const p=f.p||{},{L,bg}=gdbL(),G=gdbBusGeo(w,h),hr=1/INS.dpr(g),m=(X&&X.m)||{},H=(X&&X.H)||[],AMB='#ff9a3c',CY='#4cc9f0';
  vbg(g,w,h,bg);g.lineWidth=hr;g.font='7px '+L.mono;g.textBaseline='top';g.textAlign='left';
  /* the drive curve: what a level from -1 to 1 comes out as (drive, shape and level match as the processor works) */
  const{sq,sx,sy}=G,d=Math.max(0,Math.min(1,(+p.drive||0)/100)),shp=p.shape==='hard'?2:p.shape==='medium'?1:0,xa=Math.min(1,d*10),k=Math.exp(d*24*.11512925464970229),nrm=.25/GDBB_M.sh(shp,k*.25);
  g.strokeStyle=L.gMid;g.strokeRect(INS.px(g,sx),INS.px(g,sy),Math.round(sq),Math.round(sq));g.beginPath();g.moveTo(sx,sy+sq/2);g.lineTo(sx+sq,sy+sq/2);g.moveTo(sx+sq/2,sy);g.lineTo(sx+sq/2,sy+sq);g.stroke();
  g.strokeStyle=AMB;g.lineWidth=1.4;g.beginPath();for(let i=0;i<=48;i++){const u=-1+i/24,o=Math.max(-1.2,Math.min(1.2,u+xa*(GDBB_M.sh(shp,k*u)*nrm-u))),x=sx+(u+1)/2*sq,y=sy+sq/2-o/1.2*sq/2;i?g.lineTo(x,y):g.moveTo(x,y)}g.stroke();
  {const pk=Math.min(1,+m.i||0);if(pk>1e-4){g.fillStyle='rgba(255,154,60,.18)';const x0=sx+(1-pk)/2*sq;g.fillRect(x0,sy+1,pk*sq,sq-2)}}
  g.fillStyle=L.lab;g.fillText('DRIVE '+Math.round(d*100)+'%  '+(['SOFT','MEDIUM','HARD'][shp]),sx,5);
  /* boom: rings at the tuned note, brighter while it rings; the transient gain scrolls under them */
  const{bxs,bw,by,bh}=G,bcx=bxs+bw*.5,bcy=by+bh*.38,br=Math.min(bh*.36,bw*.3),bl=Math.min(1,(+m.b||0)*3),bm=(+p.boom||0)/100;
  for(let j=3;j>=1;j--){g.strokeStyle='rgba(76,201,240,'+(0.12+bm*.25+bl*.5/j).toFixed(3)+')';g.lineWidth=j===1?1.6:hr;g.beginPath();g.arc(bcx,bcy,br*j/3,0,7);g.stroke()}
  g.fillStyle=L.lab;g.textAlign='center';g.fillText('BOOM '+Math.round(+p.freq||60)+' HZ',bcx,bcy-4);g.fillStyle=L.mut;g.fillText(INS.note(+p.freq||60).name+'  '+Math.round(bm*100)+'%',bcx,bcy+5);g.textAlign='left';
  const ty=by+bh*.8,th=bh*.18,n=H.length,dx=bw/120;g.strokeStyle=L.gMid;g.beginPath();g.moveTo(bxs,ty);g.lineTo(bxs+bw,ty);g.stroke();
  if(n>1){g.fillStyle='rgba(255,154,60,.35)';g.beginPath();for(let i=0;i<n;i++)g.lineTo(bxs+bw-(n-1-i)*dx,ty-Math.max(-12,Math.min(12,+H[i].th||0))/12*th);for(let i=n-1;i>=0;i--)g.lineTo(bxs+bw-(n-1-i)*dx,ty-Math.max(-12,Math.min(12,+H[i].tl||0))/12*th);g.closePath();g.fill()}
  g.fillStyle=L.mut;g.fillText('TRANSIENTS '+((+p.trans||0)>0?'+':'')+Math.round(+p.trans||0)+'%',bxs,ty+th+3);
  {const out=+m.o||0,[val,u]=INS.parts(out>1e-5?20*Math.log10(out):-60,'dB',{d:1});g.textAlign='right';g.font='600 10px '+L.mono;g.fillStyle=L.ink;g.fillText(val,w-22,5);g.font='8px '+L.mono;g.fillStyle=L.unit;g.fillText(u,w-6,6);g.textAlign='left'}
  if(p.comp){g.font='7px '+L.mono;g.fillStyle=CY;g.fillText('COMP '+(Math.abs(+m.gr||0)).toFixed(1)+' DB',bxs,5)}}
function gdbBusHnd(p,w,h){const G=gdbBusGeo(w,h),{sq,sx,sy,bxs,bw,by,bh}=G,d=(+p.drive||0)/100,f0=+p.freq||60,bcx=bxs+bw*.5,bcy=by+bh*.38;
  return[{x:sx+sq*.85,y:sy+sq*(1-d),c:'#ff9a3c',l:'Drive',v:Math.round(d*100)+'%',drag:(x,y)=>{p.drive=clamp(Math.round((1-(y-sy)/sq)*100),0,100)}},
    {x:bxs+bw*Math.log(f0/30)/Math.log(5),y:bcy+Math.min(bh*.36,bw*.3)*(1-((+p.boom||0)/100)*2),c:'#4cc9f0',l:'Boom',v:Math.round(f0)+' Hz · '+Math.round(+p.boom||0)+'%',
      drag:(x,y)=>{p.freq=clamp(Math.round(30*Math.pow(5,clamp((x-bxs)/bw,0,1))),30,150);const r=Math.min(bh*.36,bw*.3);p.boom=clamp(Math.round((1-(y-bcy)/r)/2*100),0,100)}}]}
/* ---------- the devices ---------- */
const gdbG=(thr,ratio,att,rel,makeup,o)=>Object.assign({thr,ratio:String(ratio),att:String(att),rel:String(rel),makeup,range:24,hpf:20,mix:100,clip:false},o||{});
const gdbB=(drive,o)=>Object.assign({drive,shape:'soft',crunch:0,damp:20000,trans:0,boom:0,freq:60,decay:40,comp:false,out:0,mix:100},o||{});
try{if(typeof ND==='function'&&!FXDEF.glue){
  ND('glue',{name:'Glue Compressor',vw:420,grp:['Dynamics','#ff9a3c'],desc:'A bus compressor in the classic console style: holds a group or a mix together, with auto release, 2/4/10 ratios and a detector high-pass',
    hint:'Drag the dot on the curve to set the threshold · the needle shows how much it turns down',
    logo:['#ffb347','#ff6b6b','<path d="M8 34a16 16 0 0 1 32 0" stroke-width="2.4"/><path d="M24 34L33 20" stroke-width="2.8"/><circle cx="24" cy="34" r="2.4"/>','GLUE'],
    p:{thr:[-40,0,-10,'dB'],makeup:[0,24,0,'dB'],range:[1,24,24,'dB'],hpf:[20,300,20,'Hz',1],mix:[0,100,100,'%']},dial:['thr','makeup','range','hpf','mix'],
    lab:{thr:'Threshold',makeup:'Make-up',range:'Range',hpf:'Detector HPF',mix:'Mix'},init:{ratio:'4',att:'10',rel:'auto',clip:false},
    sel:[['ratio','Ratio',[['2','2:1'],['4','4:1'],['10','10:1']]],['att','Attack',[['0.1','0.1 ms'],['0.3','0.3 ms'],['1','1 ms'],['3','3 ms'],['10','10 ms'],['30','30 ms']]],
      ['rel','Release',[['0.1','0.1 s'],['0.3','0.3 s'],['0.6','0.6 s'],['1.2','1.2 s'],['auto','Auto']]],['clip','Soft clip',null,'chk']],
    pre:mergePre(PRS('Bus',[['gentle','Gentle mix glue',gdbG(-10,2,30,'auto',1)],['drums','Drum bus glue',gdbG(-16,4,10,'auto',3,{hpf:90})],['punch','Drum punch (slow attack)',gdbG(-18,4,30,'0.1',4,{hpf:60})],
        ['slam','Drum slam (parallel)',gdbG(-28,10,0.3,'0.1',10,{mix:45,clip:true})],['music','Music bus',gdbG(-12,2,10,'0.6',1.5,{hpf:60})],['vox','Vocal group',gdbG(-14,4,3,'0.3',3,{hpf:120})]]),
      PRS('Master',[['master','Master glue (1-2 dB)',gdbG(-8,2,30,'auto',1,{range:6,hpf:60})],['loud','Loud master',gdbG(-14,4,10,'auto',3,{range:8,hpf:90,clip:true})]])),
    node:c=>gdbNode(c,'al-gdb-glue',GDB_GLUE_P),draw:(g,w,h,f,X)=>gdbGlueDraw(g,w,h,f,X),hnd:gdbGlueHnd});
  ND('dbus',{name:'Drum Bus',vw:420,grp:['Colour & distortion','#ff6b6b'],desc:'Drive, crunch, transients and a tuned low boom for drums in one device',
    hint:'Drag the orange dot for drive · the blue dot sets the boom note (sideways) and amount (up)',
    logo:['#ff6b6b','#4cc9f0','<circle cx="24" cy="24" r="14" stroke-width="2.4"/><circle cx="24" cy="24" r="7" stroke-width="2" opacity=".6"/><path d="M6 24h4M38 24h4" stroke-width="2.4"/>','DRUM BUS'],
    p:{drive:[0,100,20,'%'],crunch:[0,100,0,'%'],damp:[1000,20000,20000,'Hz',1],trans:[-100,100,0,'%'],boom:[0,100,0,'%'],freq:[30,150,60,'Hz',1],decay:[0,100,40,'%'],out:[-12,12,0,'dB'],mix:[0,100,100,'%']},
    dial:['drive','crunch','damp','trans','boom','freq','decay','out','mix'],lab:{drive:'Drive',crunch:'Crunch',damp:'Damp',trans:'Transients',boom:'Boom',freq:'Boom freq',decay:'Boom decay',out:'Output',mix:'Dry/wet'},
    init:{shape:'soft',comp:false},sel:[['shape','Shape',[['soft','Soft'],['medium','Medium'],['hard','Hard']]],['comp','Compressor',null,'chk']],
    pre:mergePre(PRS('Drums',[['warm','Warm bus',gdbB(20)],['punch','Punchy kit',gdbB(30,{trans:40,comp:true})],['boom','808 boom',gdbB(15,{boom:45,freq:50,decay:60})],
        ['crush','Crushed room',gdbB(70,{shape:'hard',crunch:50,damp:9000,trans:-30,mix:70})],['tight','Tight and dry',gdbB(25,{trans:-40,damp:14000})],['lofi','Lo-fi loop',gdbB(55,{shape:'medium',crunch:30,damp:6000,mix:80})]]),
      PRS('Single drums',[['kick','Kick weight',gdbB(25,{boom:35,freq:55,decay:45,trans:20})],['snare','Snare crack',gdbB(35,{crunch:40,trans:50})],['hats','Hats grit',gdbB(30,{shape:'hard',crunch:60,damp:16000,trans:20,mix:60})]])),
    node:c=>gdbNode(c,'al-gdb-bus',GDB_BUS_P),draw:(g,w,h,f,X)=>gdbBusDraw(g,w,h,f,X),hnd:gdbBusHnd});
  /* the add-effect grid, the mixer's short names, icons and preset notes */
  try{const c=FXCAT.find(x=>x[0]==='Dynamics');if(c&&!c[1].includes('glue')){const i=c[1].indexOf('comp');c[1].splice(i+1,0,'glue')}const d=FXCAT.find(x=>x[0]==='Colour & distortion');if(d&&!d[1].includes('dbus'))d[1].push('dbus')}catch(e){}
  try{SDL_FX.glue='Glue';SDL_FX.dbus='DrumBus'}catch(e){}
  try{FXIC.glue='<path d="M4 18a8 8 0 0 1 16 0"/><path d="M12 18l5-6"/>';FXIC.dbus='<circle cx="12" cy="12" r="7"/><circle cx="12" cy="12" r="3" opacity=".6"/>'}catch(e){}
  try{Object.assign(FXMETA.glue=FXMETA.glue||{},{gentle:{t:'About 1 dB on a whole mix: it holds together without sounding squeezed.'},drums:{t:'2 to 4 dB on a drum group; the detector ignores the kick\'s lowest notes.'},punch:{t:'Slow attack lets the hits through, fast release pumps a little.'},slam:{t:'Heavy squeeze blended under the dry drums (New York style).'},music:{t:'Synths, guitars or keys on one bus.'},vox:{t:'Backing vocals or a vocal group.'},master:{t:'The classic last touch on a master: 1 to 2 dB, slow attack, auto release.'},loud:{t:'More squeeze and the soft clip for a loud master.'}})}catch(e){}
  try{Object.assign(FXMETA.dbus=FXMETA.dbus||{},{warm:{t:'A little drive for the whole kit.'},punch:{t:'Transients up and the compressor on.'},boom:{t:'A tuned low ring under the kick, like an 808.'},crush:{t:'Hard drive and crunch, blended under the dry kit.'},tight:{t:'Shorter tails, softer highs.'},lofi:{t:'Dark and gritty, for loops.'},kick:{t:'Weight and a bit of click for a single kick.'},snare:{t:'Crunch and attack on a snare.'},hats:{t:'Gritty, brighter hats.'}})}catch(e){}
  vizHelp.glue='Drag the dot on the curve for the threshold; the needle shows the gain reduction';vizHelp.dbus='Drag the orange dot for drive, the blue dot for the boom note and amount';
}}catch(e){console.warn('task GDB',e)}
/* ---------- the tabs (Ilja's device standard): presets stay at the top of the parameter side, the tab's controls under them ---------- */
function gdbTabbed(h,f){const tabs=GDB.tabs[f.type],T=document.createElement('template');T.innerHTML=h;const D=T.content.querySelector('.dev'),side=D&&D.querySelector('.fxsl');if(!side)return h;
  const U=UI.acxTabs=UI.acxTabs||{},tab=tabs.find(x=>x[0]===U[f.type])||tabs[0],tb=D.querySelector(':scope>.ndtb'),kn=[],sw=[];
  for(const k of tab[2]){const el=side.querySelector(`[data-c="fx:${f.id}:${k}"]`);if(el){kn.push(el.outerHTML);continue}const s=tb&&tb.querySelector(`[data-x="${k}"]`),lb=s&&(s.closest('label')||s);if(lb)sw.push(lb.outerHTML)}
  const bar=`<div class="acxTabs gdbtabs" role="tablist" aria-label="${esc(FXDEF[f.type].name)} parameters">${tabs.map(([k,n,,tp])=>`<button class="acxT${k===tab[0]?' on':''}" role="tab" aria-selected="${k===tab[0]}" data-acxt="${k}" data-acxu="${f.type}" title="${esc(tp)}">${esc(n)}</button>`).join('')}</div>`;
  side.innerHTML=bar+`<div class="fxk gdbk" role="tabpanel" data-gdbt="${tab[0]}">${kn.join('')}</div>`+(sw.length?`<div class="gdbsw">${sw.join('')}</div>`:'');side.className='spside gdbside';/* not .fxsl: the generic layout (devLayout) would regroup the controls and drop the tabs */if(tb)tb.remove();D.classList.add('gdbdev');return T.innerHTML}
{const _d=fxDevHtml;fxDevHtml=function(t,f,kn){const h=_d.apply(this,arguments);if(!f||!GDB.tabs[f.type]||UI.gdbTabs===false)return h;try{return gdbTabbed(h,f)}catch(e){console.warn('task GDB tabs',e);return h}}}
{const st=document.createElement('style');st.textContent=`#fxin .gdbdev .gdbside{display:flex;flex-direction:column;gap:4px}
#fxin .gdbdev .gdbtabs{flex:0 0 auto}
#fxin .gdbdev .gdbk{display:flex!important;flex-direction:row!important;flex-wrap:wrap;gap:4px 8px;align-items:flex-start;grid-template-columns:none}
#fxin .gdbdev .gdbk>.kn{margin:0!important}
#fxin .gdbdev .gdbsw{display:flex;flex-wrap:wrap;gap:4px 10px;align-items:center;font-size:11px}
#fxin .gdbdev .gdbsw>label{display:flex;align-items:center;gap:4px;white-space:nowrap}
#fxin .gdbdev .gdbsw select{height:20px;font-size:11px;padding:0 4px}`;document.head.appendChild(st)}
/* ---------- 421Thalamus: the processors' reports arrive in the meter line ("dr"); each goes into the device's node like the worklet's ---------- */
const GDBN={ix:new Map(),at:-1e9,fed:0};
function gdbX(id){let o=GDBN.ix.get(id);const now=performance.now();if(o||now-GDBN.at<500)return o;GDBN.at=now;GDBN.ix=new Map();
  try{for(const t of S.tracks.concat([MSTO])){const fx=t.fx||[];const M=t===MSTO?MFXM:(NODES.get(t.id)||{}).fxm;if(!M)continue;for(const f of fx)if(f&&(f.type==='glue'||f.type==='dbus')){const X=M.get(f.id);if(X)GDBN.ix.set(String(f.id),{X,t:f.type})}}}catch(e){}return GDBN.ix.get(id)}
function gdbIn(e){if(!e||!e.dr)return;for(const id in e.dr){const v=e.dr[id];if(!Array.isArray(v))continue;const o=gdbX(id);if(!o||!o.X)continue;const n=Math.max(1,Math.min(16,v[0]|0));let m=null;
  if(o.t==='glue'&&v.length===4)m={gr:+v[1],i:+v[2],o:+v[3]};else if(o.t==='dbus'&&v.length===7)m={i:+v[1],o:+v[2],b:+v[3],tl:+v[4],th:+v[5],gr:+v[6]};if(!m)continue;
  Object.assign(o.X.m=o.X.m||{},m);if(o.X.onmsg)for(let k=0;k<n;k++)o.X.onmsg(m);GDBN.fed+=n}}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.dr)gdbIn(e)}catch(err){}return r}}
window.GDB_HOOKS={types:['glue','dbus'],glue:gdbGlueCore,bus:gdbBusCore,stat:()=>({fed:GDBN.fed})};
/* ===== end task GDB ===== */
