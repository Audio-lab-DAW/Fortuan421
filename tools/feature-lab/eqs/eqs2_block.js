/* ---- v0.7xx (task EQS S2): the Pro EQ's spectrum in motion. Each shown Pro EQ keeps its own state (Float32Arrays made once):
   200 log-spaced points 10 Hz..22 kHz, from 421Thalamus's reports (S1) or, with 421Thalamus off, from the web analysers reduced to
   the same points. Between two reports the picture glides at the screen's rate (the new report is reached over one report gap, so
   it also makes up most of the playback path's 40 ms render-ahead); it rises fast and falls evenly in dB a second (Speed); the
   points are smoothed over a window that is narrow in the bass and wider in the treble (Resolution); Tilt (dB an octave around
   1 kHz) and Range (dB shown) shape the picture; pre is a soft filled shape, post a brighter line over a light fill; a peak line
   can hold or Freeze; on hover, the peak under the pointer (Hz, note, dBFS). Nothing is computed while nothing moves, nothing is
   drawn once it has fallen away (stopped), and the frame scheduler (PX_HOOKS.busy) keeps frames only while it still moves.
   Settings in f.p.eqs = {sp,res,tilt,rng,pk} (S3 adds the menu); defaults Medium, Medium, 4.5, 90, off. ---- */
const EQS2={DEF:{},st:new Map(),P:200,K:199/Math.log(2200),PO:199/Math.log(2200)*Math.LN2,TL:null,FR:null,FL:-200,res:{},web:null,draws:0,calc:0,skips:0,
  SP:{s:[12,40],m:[28,20],f:[60,10],v:[140,4]},RES:{l:[1/6,2/3],m:[1/24,1/6],h:[0,1/12],x:[0,0]},
  TOK:{post:'rgba(150,215,255,.9)',postF0:'rgba(76,201,240,.55)',postF1:'rgba(76,141,255,.08)',postF0b:'rgba(76,201,240,.28)',
    pre:'rgba(150,155,170,.2)',preL:'rgba(190,195,210,.32)',peak:'rgba(255,214,140,.75)',dot:'#ffd27a',read:'rgba(236,236,241,.92)',box:'rgba(8,9,12,.82)'}};
{const P=EQS2.P;EQS2.TL=new Float32Array(P);EQS2.FR=new Float32Array(P);for(let i=0;i<P;i++){EQS2.FR[i]=10*Math.exp(i/EQS2.K);EQS2.TL[i]=Math.log2(EQS2.FR[i]/1000)}}
/* the colours: a theme may add LOOK.eqsPost, eqsPre, eqsPeak (added tokens; our defaults otherwise) */
function eqsTok(k){const L=typeof LOOK==='object'&&LOOK&&!Array.isArray(LOOK)?LOOK:null,n='eqs'+k[0].toUpperCase()+k.slice(1);return L&&L[n]||EQS2.TOK[k]}
function eqsCfg(p){const c=p&&p.eqs||null;return c}
/* half-window in points per point for a Resolution (made once a choice) */
function eqsResW(r){let a=EQS2.res[r];if(a)return a;const R=EQS2.RES[r]||EQS2.RES.m,P=EQS2.P;a=new Uint8Array(P);for(let i=0;i<P;i++)a[i]=Math.round((R[0]+(R[1]-R[0])*i/(P-1))*EQS2.PO/2);return EQS2.res[r]=a}
function eqsCurve2(){const P=EQS2.P,F=()=>new Float32Array(P).fill(EQS2.FL);return{A:F(),B:F(),D:F(),K:F(),W:F(),tA:-1e9,gap:33,has:false}}
function eqsState(id){let s=EQS2.st.get(id);if(!s){s={post:eqsCurve2(),pre:eqsCurve2(),pw:new Float64Array(EQS2.P+1),tmp:new Float32Array(EQS2.P),t:-1,
    mv:false,vis:false,drawn:-1e9,poll:-1e9,pkOn:false,res:'m',xs:new Float32Array(EQS2.P),xw:-1,gr:null,grh:-1,grg:null,grb:false,src:'',wt:-1e9};EQS2.st.set(id,s)}return s}
/* smooth tmp (dB) in power over the Resolution's window into out */
function eqsSmooth(s,src,out){const P=EQS2.P,W=eqsResW(s.res),S=s.pw;S[0]=0;for(let i=0;i<P;i++)S[i+1]=S[i]+Math.pow(10,src[i]/10);
  for(let i=0;i<P;i++){const w=W[i];if(!w){out[i]=src[i];continue}const a=Math.max(0,i-w),b=Math.min(P,i+w+1),m=(S[b]-S[a])/(b-a);out[i]=m>1e-20?10*Math.log10(m):EQS2.FL}}
/* a new target for one curve: the glide starts from where the picture is now */
function eqsPut(c,s,now){const P=EQS2.P,t=c.has?Math.min(1,Math.max(0,(now-c.tA)/c.gap)):1;
  if(c.has){const d=now-c.tA;if(d>8&&d<200)c.gap=c.gap*.8+d*.2;for(let i=0;i<P;i++)c.A[i]+=(c.B[i]-c.A[i])*t}else c.A.fill(EQS2.FL);
  c.W.set(s.tmp);eqsSmooth(s,s.tmp,c.B);c.tA=now;c.has=true}
/* 421Thalamus's report (S1's meter line "eqs"): bytes -> dB (12 - b / 2) for each EQ that has a state (it is drawn) */
function eqs2In(e){const now=performance.now();for(const id in e.eqs){const s=EQS2.st.get(id),v=e.eqs[id];if(!s||!Array.isArray(v))continue;
  for(let k=0;k<2;k++){const str=v[k];if(typeof str!=='string')continue;const b=atob(str);if(b.length<EQS2.P)continue;
    for(let i=0;i<EQS2.P;i++)s.tmp[i]=12-b.charCodeAt(i)/2;eqsPut(k?s.pre:s.post,s,now)}s.src='eng';s.wt=now}}
{const _i=eqsIn;eqsIn=function(e){const r=_i.apply(this,arguments);try{if(e&&e.eqs&&UI.eqsEng!==false&&EQS2.st.size)eqs2In(e)}catch(err){}return r}}
/* the web analysers reduced to the 200 points: the loudest bin inside a point's band, or between the two nearest bins */
function eqsWebMap(n,sr){const W=EQS2.web;if(W&&W.n===n&&W.sr===sr)return W;const P=EQS2.P,lo=new Int16Array(P),hi=new Int16Array(P),fr=new Float32Array(P),bh=sr/2/n,hw=Math.pow(2,1/(2*EQS2.PO));
  for(let i=0;i<P;i++){const f=EQS2.FR[i],a=Math.ceil(f/hw/bh),b=Math.floor(f*hw/bh);if(b>=a&&a>=1){lo[i]=Math.min(n-1,a);hi[i]=Math.min(n-1,b)}else{const u=Math.min(n-1.001,f/bh);lo[i]=u|0;hi[i]=-1;fr[i]=u-(u|0)}}
  return EQS2.web={n,sr,lo,hi,fr}}
function eqsWeb(s,c,an,now){const D=INS.fft(an),n=D.length,M=eqsWebMap(n,ctx.sampleRate),P=EQS2.P,T=s.tmp,FL=EQS2.FL;
  for(let i=0;i<P;i++){let v;if(M.hi[i]>=0){v=-1e9;for(let k=M.lo[i];k<=M.hi[i];k++)if(D[k]>v)v=D[k]}else{const a=D[M.lo[i]],b=D[M.lo[i]+1];v=a+(b-a)*M.fr[i]}T[i]=v>FL&&isFinite(v)?v:FL}
  /* the analyser already moves at the screen's rate: no glide, the target is now */
  c.W.set(T);eqsSmooth(s,T,c.B);c.A.set(c.B);c.tA=now-1e3;c.has=true}
/* one step of the motion for one curve: target = the glide; rise with the attack, fall evenly; returns whether anything moved */
function eqsStep(c,dt,sp,stale,pk,now){const P=EQS2.P,FL=EQS2.FL,ka=1-Math.exp(-dt/sp[1]),fall=sp[0]*dt/1000,t=Math.min(1,Math.max(0,(now-c.tA)/c.gap)),D=c.D,K=c.K;let mv=false;
  for(let i=0;i<P;i++){const tg=stale||!c.has?FL:c.A[i]+(c.B[i]-c.A[i])*t,d0=D[i];let d;if(tg>d0)d=d0+(tg-d0)*(d0<=FL+1?1:ka);else d=Math.max(tg,d0-fall);
    if(d<FL)d=FL;if(d!==d0){D[i]=d;if(d-d0>.01||d0-d>.01)mv=true}
    if(pk){if(d>K[i])K[i]=d;else if(pk==='hold'&&K[i]>FL){K[i]=Math.max(d,K[i]-3*dt/1000);mv=mv||K[i]>FL}}}
  return mv}
/* the x of each point for this width (made once a width) */
function eqsXs(s,w){if(s.xw===w)return s.xs;for(let i=0;i<EQS2.P;i++)s.xs[i]=fX(EQS2.FR[i],w);s.xw=w;return s.xs}
/* one curve as one path: filled (and stroked) from the bottom; y from dB with Tilt and Range */
function eqsPath(g,s,a,w,h,tilt,R,close){const xs=eqsXs(s,w),P=EQS2.P,TL=EQS2.TL,k=h/(R-6);let i0=0,i1=P-1;while(i0<P-1&&xs[i0+1]<0)i0++;while(i1>0&&xs[i1-1]>w)i1--;
  g.beginPath();if(close)g.moveTo(xs[i0],h);let top=h;
  for(let i=i0;i<=i1;i++){let y=h-(a[i]+tilt*TL[i]+R)*k;y=y<0?0:y>h?h:y;if(y<top)top=y;if(!close&&i===i0)g.moveTo(xs[i],y);else g.lineTo(xs[i],y)}
  if(close){g.lineTo(xs[i1],h);g.closePath()}return top<h-.5}
/* the scale on the right for this Range and Tilt (as lane E's ineAnaScale draws it for 90 dB and 4.5) */
function eqsScale(g,w,h,R,tilt){const L=INS.look();g.font='7.5px '+L.mono;g.textAlign='right';g.textBaseline='middle';g.fillStyle=INSE.ana;
  for(let t=-20;t>-R+6;t-=20){const raw=t-INS.SPCAL,y=h-(raw+R)/(R-6)*h;if(y<44||y>h-26)continue;g.fillText(INS.num(t,0)+' dBFS',w-4,y)}
  g.textBaseline='top';g.fillText('analyzer, tilt '+tilt+' dB/oct',w-4,4);g.textAlign='left';g.textBaseline='alphabetic'}
/* vizEQ2's spectrum part: called while the display draws (p.an is not 'off') */
function eqsSpec(g,w,h,f,X){const p=f.p,c=eqsCfg(p)||EQS2.DEF,now=performance.now(),id=String(f.id),pre=p.an==='prepost';
  eqsGet(f,p.an);/* S1: tells the engine this EQ is shown */
  const s=eqsState(id),sp=EQS2.SP[c.sp]||EQS2.SP.m,tilt=c.tilt!=null&&isFinite(+c.tilt)?+c.tilt:4.5,R=c.rng===60||c.rng===120?c.rng:90,pk=c.pk==='hold'||c.pk==='freeze'?c.pk:'';
  s.res=EQS2.RES[c.res]?c.res:'m';
  /* the source: 421Thalamus while its reports come; else the web analysers (421Thalamus off, or this EQ plays there) */
  const fresh=s.src==='eng'&&now-s.wt<350;let stale=!fresh;
  if(!fresh&&X&&X.an&&ctx){const quiet=!play.on&&!(LIVE&&LIVE.size)&&!s.vis&&!s.mv;
    if(!quiet||now-s.poll>250){s.poll=now;eqsWeb(s,s.post,X.an,now);if(pre&&X.pre)eqsWeb(s,s.pre,X.pre,now);else s.pre.has=false;s.src='web';stale=false}}
  const dt=s.t<0?1e3:Math.min(1e3,Math.max(0,now-s.t));s.t=now;
  if(!pk&&s.pkOn){s.post.K.fill(EQS2.FL)}s.pkOn=!!pk;
  if(s.mv||!stale||s.vis){EQS2.calc++;const m1=eqsStep(s.post,dt,sp,stale,pk,now),m2=pre?eqsStep(s.pre,dt,sp,stale||!s.pre.has,'',now):false;s.mv=m1||m2}
  s.drawn=now;
  /* draw: nothing once it has fallen away */
  let vis=false;
  if(pre){g.fillStyle=eqsTok('pre');if(eqsPath(g,s,s.pre.D,w,h,tilt,R,true)){vis=true;g.fill();g.strokeStyle=eqsTok('preL');g.lineWidth=INS.hair(g,.5);g.stroke()}}
  if(s.grh!==h||s.grg!==g||s.grb!==pre){const gr=g.createLinearGradient(0,0,0,h);gr.addColorStop(0,eqsTok(pre?'postF0b':'postF0'));gr.addColorStop(1,eqsTok('postF1'));s.gr=gr;s.grh=h;s.grg=g;s.grb=pre}
  if(eqsPath(g,s,s.post.D,w,h,tilt,R,true)){vis=true;g.fillStyle=s.gr;g.fill();g.strokeStyle=eqsTok('post');g.lineWidth=1.2;g.stroke()}
  if(pk&&eqsPath(g,s,s.post.K,w,h,tilt,R,false)){g.strokeStyle=eqsTok('peak');g.lineWidth=INS.hair(g,.5);g.stroke()}
  s.vis=vis;if(vis)EQS2.draws++;else EQS2.skips++;
  eqsScale(g,w,h,R,tilt)}
/* on hover (empty graph): the peak under the pointer, its frequency, note and level (dBFS) */
function eqsHover(g,w,h,f){const hv=EQH.get(f);if(!hv||hv.mx==null||hv.band!=null||hv.box||f.p.an==='off')return;const s=EQS2.st.get(String(f.id));if(!s||!s.vis)return;
  const c=eqsCfg(f.p)||EQS2.DEF,tilt=c.tilt!=null&&isFinite(+c.tilt)?+c.tilt:4.5,R=c.rng===60||c.rng===120?c.rng:90,D=s.post.D,P=EQS2.P,u=Math.log(Math.max(10,xF(hv.mx,w))/10)*EQS2.K;
  let k=-1,best=-1e9;for(let i=Math.max(1,Math.round(u)-5);i<=Math.min(P-2,Math.round(u)+5);i++)if(D[i]+tilt*EQS2.TL[i]>best){best=D[i]+tilt*EQS2.TL[i];k=i}
  if(k<0||D[k]<-R-12)return;const W=s.post.W;let j=k;for(let i=Math.max(1,k-2);i<=Math.min(P-2,k+2);i++)if(W[i]>W[j])j=i;
  const a=W[j-1],b=W[j],e=W[j+1],dn=a-2*b+e,q=dn<0?Math.max(-.5,Math.min(.5,.5*(a-e)/dn)):0,fr=10*Math.exp((j+q)/EQS2.K),db=b-.25*(a-e)*q+INS.SPCAL;
  const x=fX(fr,w),y=Math.max(0,Math.min(h,h-(D[k]+tilt*EQS2.TL[k]+R)*h/(R-6)));
  g.fillStyle=eqsTok('dot');g.beginPath();g.arc(x,y,2.5,0,7);g.fill();
  const txt=fmt(fr,'Hz')+' · '+INS.note(fr).name+' · '+INS.num(db,1)+' dBFS';g.font='600 9px Inter,system-ui,sans-serif';const tw=g.measureText(txt).width+10,bx=Math.max(4,Math.min(w-tw-4,x-tw/2)),by=Math.max(4,y-22);
  g.fillStyle=eqsTok('box');rr(g,bx,by,tw,15,4);g.fill();g.fillStyle=eqsTok('read');g.fillText(txt,bx+5,by+10.5)}
/* the frame scheduler: frames stay full only while a shown spectrum still moves */
function eqsBusy(now){for(const s of EQS2.st.values())if(s.mv&&now-s.drawn<300)return true;return false}
/* PX_HOOKS is made further down the page's script: joined once the script has run */
setTimeout(()=>{try{if(typeof PX_HOOKS==='object'&&PX_HOOKS&&PX_HOOKS.busy&&!PX_HOOKS.busy.includes(eqsBusy))PX_HOOKS.busy.push(eqsBusy)}catch(e){console.error('task EQS S2',e)}},0);
/* forget the state of EQs no longer drawn (10 s) */
setInterval(()=>{const now=performance.now();for(const[id,s]of EQS2.st)if(now-s.drawn>1e4)EQS2.st.delete(id)},5000);
EQS_HOOKS.motion=()=>({states:EQS2.st.size,draws:EQS2.draws,skips:EQS2.skips,calc:EQS2.calc,moving:[...EQS2.st.values()].some(s=>s.mv)});
/* ---- end task EQS S2 ---- */
