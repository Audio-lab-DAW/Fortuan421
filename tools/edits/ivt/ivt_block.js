/* ===== task IVT: one touch engine for every instrument picture (Ilja, 12 Dec 2026) =====
   Every picture on the left of an instrument gets handles you can grab: they light up under the mouse, show a small
   number while you hover or drag, and move the same values as the knobs. One engine for all pictures:
   - no loop, timer, canvas or light of its own: the handles are painted in the picture's own drawIV pass (frame batch);
   - three listeners on the document; boxes are read only on a pointer event, never in a frame;
   - a picture registers with ivtReg(key,(I,w,h)=>[{id,x,y,c,tag(),set(I,x,y,dx,dy)}...]); `ro` = the picture already
     drags this handle itself (Plant), the engine only adds the hover light and the number.
   UI.ivtX=false switches it all off (the pictures behave as before). */
const IVT={reg:{},push:{},hov:null,drag:null,hold:null,t0:0};
const ivtHz=f=>f>=1000?(f/1000).toFixed(f>=10000?1:2)+' kHz':Math.round(f)+' Hz',ivtMs=s=>s>=1?s.toFixed(2)+' s':Math.round(s*1000)+' ms';
function ivtOn(){return UI.ivtX!==false}
function ivtReg(k,f,push){IVT.reg[k]=f;if(push)IVT.push[k]=push;if(typeof PL2!=='undefined'&&PL2[k]&&!PL2[k]._ivt){const d=PL2[k],n=function(g,w,h,I){d.apply(this,arguments);ivtPaint(g,w,h,k,I)};n._ivt=1;PL2[k]=n}}
const ivtKey=cv=>cv.dataset.k||(cv.classList.contains('qsviz')?'qsv':cv.classList.contains('phiviz')?'phi_'+cv.dataset.pho:'');
function ivtAt(cv,e){const f=IVT.reg[ivtKey(cv)],t=curT();if(!f||!t||!t.inst)return null;const p=ivPt(e,cv),hs=f(t.inst,p.w,p.h,cv);let b=null,bd=1e9;for(const h of hs){const d=Math.hypot(h.x-p.x,h.y-p.y);if(d<bd){bd=d;b=h}}return{t,I:t.inst,p,b,bd}}
function ivtCv(e){const cv=e.target&&e.target.closest&&e.target.closest('canvas.ivz,canvas.qsviz,canvas.phiviz');return cv&&IVT.reg[ivtKey(cv)]&&fxin.contains(cv)&&ivtOn()?cv:null}
function ivtHov(n){const a=IVT.hov;if(a&&n&&a.cv===n.cv&&a.id===n.id)return;if(a&&a.cv.isConnected&&(!n||n.cv!==a.cv))a.cv.style.cursor='';if(n&&(!a||a.cv!==n.cv))n.cv.style.cursor='grab';IVT.hov=n;IVT.t0=performance.now()}
function ivtMove(e){const D=IVT.drag,cv=D.cv;if(!cv.isConnected){IVT.drag=null;return}const p=ivPt(e,cv);D.h.set(D.I,p.x,p.y,p.x-D.x0,p.y-D.y0);if(IVT.push[D.k])try{IVT.push[D.k](D.I)}catch(x){}paintAll(fxin);changed(false)}
function ivtTag(g,w,h,x,y,txt,col,mx){g.font='600 9px Inter,system-ui,sans-serif';const tw=g.measureText(txt).width+10,bx=clamp(x+11,2,(mx||w)-tw-2),by=y-24<2?y+10:y-24;g.fillStyle='rgba(8,9,13,.9)';g.beginPath();g.roundRect(bx,by,tw,15,4);g.fill();g.strokeStyle=col;g.globalAlpha=.55;g.lineWidth=1;g.stroke();g.globalAlpha=1;g.fillStyle='#fff';g.textAlign='left';g.textBaseline='alphabetic';g.fillText(txt,bx+5,by+11)}
function ivtPaint(g,w,h,k,I,cv){const f=IVT.reg[k];if(!f||!ivtOn())return;let hs;try{hs=f(I,w,h,cv)}catch(e){return}const H=IVT.drag||IVT.hold||IVT.hov,mine=H&&H.k===k&&(H.I===I||k.startsWith('pl_')),act=mine?H.id:null,dr=mine&&!!(IVT.drag||IVT.hold),e=Math.min(1,(performance.now()-IVT.t0)/90);
  g.save();g.setLineDash([]);g.globalAlpha=1;g.lineJoin='round';
  for(const q of hs){const hot=q.id===act,col=q.c||'#fff';if(q.draw)q.draw(g,hot,dr);if(q.ro&&!hot)continue;const r=hot?4+2.5*e:3.4;
    if(hot){g.globalAlpha=dr?.3:.2;g.fillStyle=col;g.beginPath();g.arc(q.x,q.y,r+5*e,0,7);g.fill();g.globalAlpha=1}
    g.fillStyle=hot?col:'#0b0c11';g.beginPath();g.arc(q.x,q.y,r,0,7);g.fill();g.strokeStyle=hot?'#fff':col;g.lineWidth=hot?1.6:1.5;g.stroke();
    if(!hot){g.fillStyle=col;g.beginPath();g.arc(q.x,q.y,1.2,0,7);g.fill()}}
  if(act!=null){const q=hs.find(q=>q.id===act);if(q&&q.tag)ivtTag(g,w,h,q.x,q.y,q.tag(),q.c||'#fff',hs.mx)}
  g.restore()}
document.addEventListener('pointermove',e=>{if(IVT.drag){e.stopPropagation();ivtMove(e);return}if(e.buttons)return;const cv=ivtCv(e);if(!cv){if(IVT.hov)ivtHov(null);return}const a=ivtAt(cv,e);ivtHov(a&&a.b&&a.bd<13?{cv,k:ivtKey(cv),id:a.b.id,I:a.I}:null)},true);
document.addEventListener('pointerdown',e=>{if(e.button!==0)return;const cv=ivtCv(e);if(!cv)return;const a=ivtAt(cv,e);if(!a||!a.b)return;const n={cv,k:ivtKey(cv),id:a.b.id,I:a.I};
  if(a.b.ro){IVT.hold=n;IVT.t0=performance.now()-90;return}if(a.bd>=13)return;e.stopPropagation();e.preventDefault();pushUndo();try{cv.setPointerCapture(e.pointerId)}catch(x){}
  IVT.drag={...n,h:a.b,x0:a.p.x,y0:a.p.y};IVT.hov=n;cv.style.cursor='grabbing';ivtMove(e)},true);
for(const ev of['pointerup','pointercancel'])document.addEventListener(ev,e=>{IVT.hold=null;const D=IVT.drag;if(!D)return;e.stopPropagation();IVT.drag=null;if(D.cv.isConnected)D.cv.style.cursor='grab'},true);
/* Acid: the peak of the 303 filter (cutoff, resonance) and how far the envelope opens it */
ivtReg('acid',(I,w,h)=>{const X=f=>Math.log(f/30)/Math.log(700)*w,F=x=>30*Math.pow(700,x/w),q=Math.max(.7,I.res/2.2),px=X(I.cut),py=h/2-clamp(40*Math.log10(q),-40,24)*2.2,ey=h-22,ex=clamp(X(I.cut*Math.pow(2,I.env/100*5)),px+2,w-8);
  return[{id:'env',x:ex,y:ey,c:'#ffd27a',tag:()=>'Env mod '+Math.round(I.env)+'%',draw:g=>{g.strokeStyle='rgba(255,210,122,.45)';g.lineWidth=1;g.setLineDash([2,3]);g.beginPath();g.moveTo(px,ey);g.lineTo(ex,ey);g.stroke();g.setLineDash([])},
     set:(I,x)=>{I.env=clamp(Math.log2(Math.max(1,F(x)/I.cut))/5*100,0,100)}},
    {id:'cut',x:px,y:py,c:'#ff9a3c',tag:()=>ivtHz(I.cut)+' · reso '+I.res.toFixed(1),set:(I,x,y)=>{I.cut=clamp(F(x),60,8000);I.res=clamp(Math.pow(10,(h/2-y)/88)*2.2,0,30)}}]});
{const d=drawIV2;drawIV2=function(g,w,h,k,I){d.apply(this,arguments);if(k==='acid')ivtPaint(g,w,h,k,I)}}
/* the basic synths (Saw lead, Square, Sub, Bass, Reese, Pad, Strings, Pluck, Keys): filter point and the envelope's three points */
ivtReg('du_basic',(I,w,h)=>{const P=PRESETS[I.preset]||{},v=k=>I[k]??P[k]??IPAR[k][2],tall=h>=150,B=tall?[[0,0,w,h/2],[0,h/2,w,h/2]]:[[0,0,w/2,h],[w/2,0,w/2,h]],o=[];
  {const[x0,y0,W,H]=B[0],L=x0+8,R=x0+W-8,T=y0+20,Bt=y0+H-10;o.push({id:'flt',x:L+(R-L)*Math.log(v('cutoff')/30)/Math.log(20000/30),y:T+(Bt-T)*(18-clamp(v('res'),-42,18))/60,c:'#3ecf8e',tag:()=>ivtHz(v('cutoff'))+' · reso '+v('res').toFixed(1),
    set:(I,x,y)=>{I.cutoff=clamp(30*Math.pow(20000/30,(x-L)/(R-L)),60,18000);I.res=clamp(18-(y-T)/(Bt-T)*60,.1,18)}})}
  {const[x0,y0,W,H]=B[1],a=v('a'),d=v('d'),s=v('s'),r=v('r'),L=x0+8,R=x0+W-8,T=y0+22,Bt=y0+H-10,f=t=>Math.pow(t,.45),fi=u=>Math.pow(Math.max(0,u),1/.45),wa=f(a),wd=f(d),wr=f(r),sx=(R-L)/(wa+wd+.55+wr),xa=L+wa*sx,xd=xa+wd*sx,xh=xd+.55*sx,ys=Bt-(Bt-T)*s,c='#6ea3ff';
    o.push({id:'a',x:xa,y:T,c,tag:()=>'Attack '+ivtMs(v('a')),set:(I,x,y,dx)=>{I.a=clamp(fi(wa+dx/sx),.001,2)}},
      {id:'d',x:xd,y:ys,c,tag:()=>'Decay '+ivtMs(v('d'))+' · sustain '+Math.round(v('s')*100)+'%',set:(I,x,y,dx,dy)=>{I.d=clamp(fi(wd+dx/sx),.01,2);I.s=clamp(s-dy/(Bt-T),0,1)}},
      {id:'r',x:xh+(R-xh)*.375,y:ys+(Bt-ys)*.75,c,tag:()=>'Release '+ivtMs(v('r')),set:(I,x,y,dx)=>{I.r=clamp(fi(wr+dx/sx),.01,4)}})}
  return o});
/* Plant already drags its cards itself: light and numbers only */
ivtReg('pl_f',(I,w,h)=>[{id:'f',ro:1,x:Math.log(I.cut/20)/Math.log(1000)*w,y:clamp(h*.55-20*Math.log10(I.res)/24*h*.45,8,h-8),c:PLC.f,tag:()=>ivtHz(I.cut)+' · Q '+I.res.toFixed(2)+(I.fenv>0?' · bloom '+Math.round(I.fenv)+'%':'')}]);
ivtReg('pl_e',(I,w,h)=>{const P=plEnvPts(I,w,h);return[{id:'a',ro:1,x:P.ax,y:P.yt,c:PLC.e,tag:()=>'Attack '+ivtMs(I.a)},{id:'d',ro:1,x:P.dx,y:P.sy,c:PLC.e,tag:()=>'Decay '+ivtMs(I.d)+' · sustain '+Math.round(I.s*100)+'%'},{id:'r',ro:1,x:P.rx,y:P.yb,c:PLC.e,tag:()=>'Release '+ivtMs(I.r)}]});
ivtReg('pl_l',(I,w,h)=>[{id:'l',ro:1,x:w*.5,y:h*.58,c:PLC.l,tag:()=>'Rate '+I.lfo.toFixed(2)+' Hz · depth '+Math.round(I.lamt)+'%'}]);
ivtReg('pl_a',(I,w,h)=>[{id:'m',ro:1,x:w-3,y:h-(h-16)*(1-I.morph),c:PLC.a,tag:()=>'A '+Math.round((1-I.morph)*100)+'% · detune '+Math.round(I.det)+' ct'}]);
ivtReg('pl_b',(I,w,h)=>[{id:'m',ro:1,x:w-3,y:h-(h-16)*I.morph,c:PLC.b,tag:()=>'B '+Math.round(I.morph*100)+'% · detune '+Math.round(I.det)+' ct'}]);
/* batch 2: Sub, Psy Bass, Growl. Their pictures lie full width behind the controls, so the handles use the same left part as the drawing */
const ivtThumb=()=>typeof IBCTX!=='undefined'&&!!IBCTX,IVTM=new WeakMap();
function ivtMemo(I,key,f){let m=IVTM.get(I);if(!m||m.k!==key){m={k:key,v:f()};IVTM.set(I,m)}return m.v}
ivtReg('sbs_main',(I,w,h)=>{if(ivtThumb())return[];const g=k=>I[k]??SBSP[k][2],xr=I.kOpen!==false?Math.max(200,w-SBSW):w-34,x0=14,x1=xr-14,yb=h-22,wy1=Math.round(h*.33),sy0=wy1+24,X=f=>x0+Math.log(f/20)/Math.log(100)*(x1-x0),Y=d=>sy0+Math.min(1,Math.max(0,-d/60))*(yb-sy0),note=SBSN.get(I)??31,
   S=ivtMemo(I,[note,I.oc||0,I.wv,...Object.keys(SBSP).map(k=>I[k]??'')].join('|'),()=>sbsSpec(I,note)),o=[],AC='#b8f24a';
  for(const k of[2,3]){const f=k*S.f;if(f>2000||k>S.n&&0)continue;const m=k<=S.n?Math.hypot(S.a[k],S.b[k]):0,key='h'+k,v0=g(key);o.push({id:key,x:X(f),y:m>1e-3?Y(20*Math.log10(m)):yb-5,c:AC,tag:()=>(k===2?'2nd':'3rd')+' overtone '+Math.round(g(key))+'%',set:(I,x,y,dx,dy)=>{I[key]=clamp(v0-dy/(yb-sy0)*140,0,100)}})}
  {const c=g('cut');o.push({id:'cut',x:c>=19500?x1:X(clamp(c,20,2000)),y:sy0,c:'#ffd27a',tag:()=>g('cut')>=19500?'Low pass open':'Low pass '+ivtHz(g('cut')),set:(I,x)=>{I.cut=x>=x1-3?20000:clamp(20*Math.pow(100,(x-x0)/(x1-x0)),40,20000)}})}
  if(I.rt!==false)o.push({id:'ph',x:x0+(x1-x0)*((((I.ph??0)%360)+360)%360)/360,y:wy1-5,c:'#fff',tag:()=>'Start '+Math.round(g('ph'))+'°',set:(I,x)=>{I.ph=clamp(Math.round((x-x0)/(x1-x0)*360),0,360)}});
  o.mx=xr;return o},I=>sbsPush(I));
ivtReg('psb_main',(I,w,h)=>{if(ivtThumb())return[];const g=k=>I[k]??PSBP[k][2],xr=I.kOpen!==false?Math.max(200,w-PSBW):w-34,x0=14,x1=xr-14,wy1=Math.round(h*.6),sy0=wy1+20,yb=h-20,bpm=Math.round((S.bpm||145)*100)/100,R=psbNote(I,PSBN.get(I)??33,bpm),P=R.P,beat=R.spb,t0=-beat*.04,t1=beat*1.04,X=t=>x0+(t-t0)/(t1-t0)*(x1-x0),o=[];
  const pdv=I.pon?P.pdv:4,stp=beat/pdv;let lst=-1;for(let s=0;s<pdv;s++)if((I.pon?P.pat.charCodeAt(s)-48:(s===0?0:1))>0)lst=s;
  if(lst>=0&&P.go){const gt0=g('gt'),sw=X(stp)-X(0);o.push({id:'gt',x:X(lst*stp+(R.last-R.s0)/R.sr),y:wy1-6.5,c:'#96ebb4',tag:()=>'Gate '+Math.round(g('gt'))+'%',set:(I,x,y,dx)=>{I.gt=clamp(gt0+dx/sw*100,20,95)}})}
  {const XF=f=>x0+Math.log(f/20)/Math.log(250)*(x1-x0),ya=sy0+4,yr=(yb-sy0)*.55,cx=XF(clamp(g('cut'),20,5000)),cy=ya+(1-g('res')/95)*yr;
   o.push({id:'cut',x:cx,y:cy,c:'#ffd666',tag:()=>ivtHz(g('cut'))+' · reso '+Math.round(g('res'))+'%',draw:gx=>{gx.strokeStyle='rgba(255,214,102,.4)';gx.lineWidth=1;gx.setLineDash([3,3]);gx.beginPath();gx.moveTo(cx+.5,sy0);gx.lineTo(cx+.5,yb);gx.stroke();gx.setLineDash([])},
     set:(I,x,y)=>{I.cut=clamp(20*Math.pow(250,(x-x0)/(x1-x0)),40,8000);I.res=clamp((1-(y-ya)/yr)*95,0,95)}})}
  o.mx=xr;return o},I=>psbPush(I));
ivtReg('grw_main',(I,w,h)=>{const P=grwPar(I),L=8,R=w-8,T=20,B=h-18,lf=x=>L+(Math.log(x/80)/Math.log(100))*(R-L),F=[0,0,0],nm=p=>['OO','OH','AH','ER','EH','EE'][Math.round(clamp(p,0,1)*5)],va=P.va/100,vb=va+(P.vb/100-va)*P.depth/100,
   pt=pos=>{grwVow(pos,F);let a=.06;for(let b=0;b<3;b++){const d=Math.log2(F[1]/F[b])*P.q*.55;a+=(b===0?1:b===1?.85:.55)/(1+d*d)}return[lf(F[1]),B-Math.min(1,a*.62)*(B-T)]},A=pt(va),Bp=pt(vb);
  const mk=(id,k,p,c,lab)=>({id,x:p[0],y:p[1],c,tag:()=>lab+' '+nm((I[k]??GWP[k][2])/100)+' '+Math.round(I[k]??GWP[k][2])+'% · sharp '+(+(I.q??GWP.q[2])).toFixed(1),set:(I,x,y,dx,dy)=>{I[k]=clamp(P[k]+dx/(R-L)*250,0,100);I.q=clamp(P.q-dy/(B-T)*30,1,24)}});
  return[mk('b','vb',Bp,'#b583ff','To'),mk('a','va',A,'#4cc9f0','From')]});

/* batch 3: FM6 (each operator's level bar is a small slider), the drum designers (pitch and decay on the waveform) */
ivtReg('fm6_main',(I,w,h)=>{if(ivtThumb()||w<400)return[];const P=fm6Par(I,1),AL=FM6ALG[P.alg],wl=w>600&&I.kOpen!==false?w-480:w,Y=fm6Lay(AL,wl,h),o=[];
  for(let k=0;k<6;k++){const q=Y.pos[k],x0=q.x-Y.bw/2+2,bw=Y.bw-4,key='l'+(k+1);o.push({id:key,x:x0+Math.max(2,bw*P.l[k]),y:q.y+Y.bh/2-3.5,c:fm6Col(k),tag:()=>'Operator '+(k+1)+' level '+Math.round(I[key]??FM6P[key][2])+'% · x'+(+P.r[k].toFixed(2)),set:(I,x)=>{I[key]=clamp(Math.round((x-x0)/bw*100),0,100)}})}
  o.mx=wl;return o},I=>fm6Push(I));
ivtReg('pz_main',(I,w,h)=>{const ty=PZD[I.preset],P=ty&&PZP[ty];if(!P)return[];const col=PZI[ty].col,g=k=>I[k]??P[k][2],dk=P.dec?'dec':P.tail?'tail':null,pk=P.tune?'tune':P.freq?'freq':P.pitch?'pitch':null,o=[];
  if(dk){const v0=g(dk);o.push({id:dk,x:w-14,y:h/2,c:col,tag:()=>PZL[dk]+' '+ivtMs(g(dk)),set:(I,x,y,dx)=>{I[dk]=clamp(v0*Math.exp(dx/110),P[dk][0],P[dk][1])}})}
  if(pk){const v0=g(pk),lo=P[pk][0],hi=P[pk][1],u=Math.log(v0/lo)/Math.log(hi/lo);o.push({id:pk,x:14,y:h-16-u*(h-36),c:'#fff',tag:()=>PZL[pk]+' '+(P[pk][3]==='Hz'?ivtHz(g(pk)):(+g(pk)).toFixed(1)),set:(I,x,y)=>{I[pk]=lo*Math.pow(hi/lo,clamp((h-16-y)/(h-36),0,1))}})}
  return o});
/* batch 4: pictures that already drag themselves get the hover light and the number (ro) */
{const d=drawIV,keys={sfx2:(I,w,h)=>{if(I.kind==='multi')return[];const G=sfGeo(w,h),o=[];for(const ck of['pc','ac']){const c=ck==='pc'?sfPC(I):sfAC(I),pts=[[0,c[0]],c[1],[1,c[2]]],lab=ck==='pc'?'Pitch / filter ':'Level ';pts.forEach((q,i)=>o.push({id:ck+i,ro:1,x:G.x0+q[0]*(G.x1-G.x0),y:G.y1-q[1]*(G.y1-G.y0),c:ck==='pc'?'#4cc9f0':'#e6e8f5',tag:()=>lab+Math.round(q[1]*100)+'%'+(i===1?' at '+Math.round(q[0]*100)+'%':'')}))}return o},
   perc:(I,w,h)=>[{id:'m',ro:1,x:20+I.pos*(w-40),y:h*.52-38+(1-I.stiff/100)*8,c:'#fff',tag:()=>'Hit point '+Math.round(I.pos*100)+'% · hardness '+Math.round(I.stiff)+'%'}],
   samp:(I,w,h)=>I.mode==='grain'?[{id:'p',ro:1,x:I.pos*w,y:h/2,c:'#4cc9f0',tag:()=>'Position '+Math.round(I.pos*100)+'%'}]:[{id:'s',ro:1,x:I.start*w,y:5,c:'#f5c84c',tag:()=>'Start '+Math.round(I.start*100)+'%'},{id:'e',ro:1,x:I.end*w,y:h-5,c:'#f5c84c',tag:()=>'End '+Math.round(I.end*100)+'%'}],
   plant:(I,w,h)=>[{id:'s',ro:1,x:I.morph*w,y:h-(Math.log(I.cut/60)/Math.log(300))*h,c:'#8fe3ff',tag:()=>'Morph '+Math.round(I.morph*100)+'% · tone '+ivtHz(I.cut)}]};
 for(const k in keys)IVT.reg[k]=keys[k];
 /* these are drawn inside drawIV itself, so their light is painted right after it */
 drawIV=function(){d.apply(this,arguments);if(!ivtOn())return;const H=IVT.hold||IVT.hov;if(!H||!keys[H.k]||!H.cv.isConnected)return;const t=curT();if(!t||t.inst!==H.I)return;const r=fit(H.cv);ivtPaint(r.g,r.w,r.h,H.k,H.I)}}
/* batch 5: Bounce gets two handles; Wavetable, Venom, Emit, Vector Grain and Vector FM drag themselves and get the light and numbers */
ivtReg('bbi_main',(I,w,h)=>{if(ivtThumb())return[];const g=k=>I[k]??BBIP[k][2],RW=I.kOpen!==false?Math.max(200,w-BBIW):w-34,L=16,T=22,KB=h-26,gx=RW-12,y0=T+12,y1=KB-16,u=Math.log(g('grav')/.2)/Math.log(20),gy=y0+u*(y1-y0),sx=L+(RW-L)*(.5+g('spr')/200);
  const o=[{id:'grav',x:gx,y:gy,c:'#ffd27a',tag:()=>'Gravity '+(+g('grav')).toFixed(2)+'x',draw:c=>{c.strokeStyle='rgba(255,210,122,.5)';c.lineWidth=1.2;c.beginPath();c.moveTo(gx,y0-6);c.lineTo(gx,gy+12);c.moveTo(gx-4,gy+7);c.lineTo(gx,gy+12);c.lineTo(gx+4,gy+7);c.stroke()},set:(I,x,y)=>{I.grav=clamp(.2*Math.pow(20,clamp((y-y0)/(y1-y0),0,1)),.2,4)}},
    {id:'spr',x:sx,y:KB+5,c:'#fff',tag:()=>'Key spread '+Math.round(g('spr'))+'%',set:(I,x)=>{I.spr=clamp(Math.round(((x-L)/(RW-L)-.5)*200),0,100)}}];o.mx=RW;return o},I=>bbiPush(I));
ivtReg('wt_main',(I,w,h)=>[{id:'p',ro:1,x:8+(I.pos??0)*(w*.62-16),y:h-14-(Math.log((I.cut??1800)/60)/Math.log(300))*(h-34),c:'#4cc9f0',tag:()=>'Position '+Math.round((I.pos??0)*100)+'% · tone '+ivtHz(I.cut??1800)}]);
ivtReg('vn_flt',(I,w,h)=>[{id:'f',ro:1,x:Math.log((I.fc??2000)/20)/Math.log(1000)*w,y:8+(1-(I.fr??0))*(h-16),c:'#3ecf8e',tag:()=>ivtHz(I.fc??2000)+' · reso '+Math.round((I.fr??0)*100)+'%'}]);
ivtReg('vn_osc',(I,w,h)=>['a','b'].map(s=>({id:s,ro:1,x:(s==='a'?4:w/2+2)+2+(I[s+'p']??0)*(w/2-14),y:h-5,c:s==='a'?'#4cc9f0':'#ff6bb5',tag:()=>'Wave '+s.toUpperCase()+' position '+Math.round((I[s+'p']??0)*100)+'%'})));
{const rng=geo=>(I,w,h)=>{if(ivtThumb())return[];const G=geo(w,h,I),FW=G.fx1-G.fx0,FH=G.fy1-G.fy0,o=[];for(const[k,d]of[['x0',0],['x1',1]])o.push({id:k,ro:1,x:G.fx0+(I[k]??d)*FW,y:G.by,c:'#ffb347',tag:()=>'Across '+Math.round((I.x0??0)*100)+' to '+Math.round((I.x1??1)*100)+'%'});
   for(const[k,d]of[['y0',0],['y1',1]])o.push({id:k,ro:1,x:G.bx,y:G.fy1-(I[k]??d)*FH,c:'#ffb347',tag:()=>'Up '+Math.round((I.y0??0)*100)+' to '+Math.round((I.y1??1)*100)+'%'});o.mx=G.fx1+12;return o};
 ivtReg('vg_main',rng(vgGeo));ivtReg('vfm_main',rng(vfmGeo))}
ivtReg('em_main',(I,w,h)=>{if(ivtThumb())return[];const G=emGeo(w,h,I),k=I.etab==='2'?2:1;if(k===1?I.on1===false:!I.on2)return[];const R=emRect(I,k,G),cx=R.x+R.w/2,cy=R.y+R.h/2,am=emSA(I['ang'+k]??0,G),pc=v=>Math.round((v??0)*100);
  return[{id:'m',ro:1,x:cx,y:cy,c:'#fff',tag:()=>'Emitter '+k+' at '+pc(I['rx'+k])+', '+pc(I['ry'+k])+'%'},{id:'s',ro:1,x:R.x+R.w-2,y:R.y+R.h-2,c:'#ffb347',tag:()=>'Size '+pc(I['rw'+k])+' × '+pc(I['rh'+k])+'%'},{id:'a',ro:1,x:cx+Math.cos(am)*36,y:cy+Math.sin(am)*36,c:'#ffb347',tag:()=>'Direction '+Math.round(I['ang'+k]??0)+'°'}]});
/* batch 6: Quasar and the physical instruments draw on their own canvases and repaint only when something changed.
   Before their tick: if the handles moved or the hover changed, their "already drawn" key is cleared; after it: a canvas
   that was just repainted gets its handles. Nothing happens on a frame where neither changed. */
function ivtXEach(f){if(typeof qsvList==='function')for(const cv of qsvList())f(cv,'_qsk');if(typeof phiList==='function')for(const cv of phiList())f(cv,'_phk')}
{const d=drawIV;drawIV=function(){const on=ivtOn()&&!IBCTX,t=on?curT():null,I=t&&t.inst;
  if(I)ivtXEach((cv,kk)=>{const k=ivtKey(cv),f=IVT.reg[k];if(!f||!fxin.contains(cv))return;const r=fitRect(cv);if(!r.width)return;let sg='';try{const H=IVT.drag||IVT.hold||IVT.hov,hot=H&&H.cv===cv?H.id+':'+Math.round(Math.min(1,(performance.now()-IVT.t0)/90)*3)+(IVT.drag?'d':''):'';for(const q of f(I,r.width/ZOOM,r.height/ZOOM,cv))sg+=Math.round(q.x*2)+','+Math.round(q.y*2)+';';sg+=hot}catch(e){return}if(cv._ivs!==sg){cv._ivs=sg;cv[kk]=null}cv._ivb=cv[kk]});
  const r=d.apply(this,arguments);
  if(I)ivtXEach((cv,kk)=>{if(cv[kk]==null||cv[kk]===cv._ivb||!IVT.reg[ivtKey(cv)]||!fxin.contains(cv))return;const q=fit(cv);ivtPaint(q.g,q.w,q.h,ivtKey(cv),I,cv)});
  return r}}
ivtReg('qsv',(I,w,h,cv)=>{const c=cv&&QSV.cache.get(cv),G=(c&&c.geo)||qsvGeo(w,h,I),m0=+I.mass||0,d0=Math.max(2,+I.dout||12),o=[];
  o.push({id:'mass',x:G.cx+G.R,y:G.cy,c:'#e8a255',tag:()=>'Mass '+Math.round(+I.mass||0)+'%',set:(I,x,y,dx)=>{I.mass=clamp(Math.round(m0+dx*2),IVTQ[0],IVTQ[1])}});
  o.push({id:'dout',x:G.cx-G.Ro,y:G.cy,c:'#ffd68a',tag:()=>'Disk edge '+(+I.dout||12).toFixed(1)+' r',set:(I,x,y,dx)=>{I.dout=clamp(d0*Math.exp(-dx/30),Math.max(2,(+I.din||1)+1),40)}});
  if(qsvDb(+I.bin)){const r0=+I.bratio||.8,d=G.R*3.25,a=.12*2*Math.PI;o.push({id:'bratio',x:G.cx+Math.cos(a)*d,y:G.cy+Math.sin(a)*d*.5,c:'#fff',tag:()=>'Second hole '+Math.round((+I.bratio||.8)*100)+'%',set:(I,x,y,dx,dy)=>{I.bratio=clamp(Math.round((r0-dy/70)*100)/100,.05,1)}})}
  return o});
const IVTQ=(()=>{try{const q=typeof QSP==='object'&&QSP&&Array.isArray(QSP.mass)?QSP.mass:null;return q?[q[0],q[1]]:[0,150]}catch(e){return[0,150]}})();
if(typeof PHY==='object'&&PHY.reg){
 if(PHY.reg.rmat)ivtReg('phi_rmat',(I,w,h)=>{const P=PHY.reg.rmat.p,g=k=>+(I[k]??P[k][2]),cx=w/2,cy=h/2-4,W=w*.78,x0=cx-W/2,s0=g('size'),sx=x0+W*g('strike')/100,px=x0+W*g('pick')/100,st=(x,y,c)=>gx=>{gx.strokeStyle=c;gx.globalAlpha=.45;gx.lineWidth=1;gx.setLineDash([2,3]);gx.beginPath();gx.moveTo(x,y);gx.lineTo(x,cy);gx.stroke();gx.setLineDash([]);gx.globalAlpha=1};
   return[{id:'strike',x:sx,y:cy-h*.3,c:'#ffd68a',tag:()=>'Strike at '+Math.round(g('strike'))+'%',draw:st(sx,cy-h*.3,'#ffd68a'),set:(I,x)=>{I.strike=clamp(Math.round((x-x0)/W*100),0,100)}},
     {id:'pick',x:px,y:cy+h*.3,c:'#e8a255',tag:()=>'Pick-up at '+Math.round(g('pick'))+'%',draw:st(px,cy+h*.3,'#e8a255'),set:(I,x)=>{I.pick=clamp(Math.round((x-x0)/W*100),0,100)}},
     {id:'size',x:Math.min(w-8,cx+W/2+10),y:cy,c:'#fff',tag:()=>'Size '+g('size').toFixed(2)+'x',set:(I,x,y,dx)=>{I.size=clamp(Math.round(s0*Math.exp(dx/70)*100)/100,P.size[0],P.size[1])}}]});
 if(PHY.reg.fila)ivtReg('phi_fila',(I,w,h)=>{const P=PHY.reg.fila.p,g=k=>+(I[k]??P[k][2]),x0=18,W=w-36,cy=h/2-6,Lf=I.len==='Real'||I.len==null?1:(+I.len||1),fx=v=>clamp(phyFold(v/100*Lf),.02,.98),inv=x=>clamp(Math.round((x-x0)/W*100/Lf),0,100);
   return[{id:'pick',x:x0+W*fx(g('pick')),y:cy+h*.22+10,c:'#fff',tag:()=>'Pick-ups at '+Math.round(g('pick'))+'%',set:(I,x)=>{I.pick=inv(x)}},
     ...(P.pwid?[{id:'pwid',x:x0+W*fx(g('pick')+g('pwid')*.2),y:cy+h*.22+10,c:'#9fd8ff',tag:()=>'Pick-up width '+Math.round(g('pwid'))+'%',set:(I,x)=>{I.pwid=clamp(Math.round(((x-x0)/W*100/Lf-g('pick'))*5),P.pwid[0],P.pwid[1])}}]:[]),
     {id:'strike',x:x0+W*fx(g('strike')),y:cy+h*.22,c:'#e8a255',tag:()=>'Strike at '+Math.round(g('strike'))+'%',set:(I,x)=>{I.strike=inv(x)}}]})}
/* Proxima Centauri, Element 115: what a camera sees next to a radioactive source. Each frame a few single pixels of the
   sensor are hit (green most often, then blue, some white: one colour site of the sensor per hit), slanted hits leave a
   short track, and above 100 % (critical) the blue Cherenkov glow of a reactor appears under the fuel. The hits thin out
   with the square of the distance from the fuel, follow the loudness of the sound (it crackles with the sound) and come in
   bursts when Stability is low. Drawn inside the reactor's own zone of the cockpit (no layer, loop or timer of its own);
   still = a fixed sprinkle that only changes with the knob. Off: UI.ivtRad=false, Lightest. */
function ivtRadSig(e115,env,t,lod,calm){if(UI.ivtRad===false||!(e115>3))return'';return(env>0&&!calm?Math.floor(t*(lod?15:30)):'s'+Math.round(e115))+'|'}
function ivtRad(c,q,e115,env,t,lod,calm,stab,clip){if(UI.ivtRad===false||!(e115>3)||document.body.classList.contains('fxmin'))return;const lvl=Math.min(1,e115/150),live=env>0&&!calm,crit=e115>100;
  let s=(Math.imul((live?Math.floor(t*(lod?15:30)):0)+1,2654435761)^Math.imul(Math.round(e115*10)+7,40503))>>>0;const rnd=()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return s/4294967296};
  const sx=q.x,sy=q.y-q.r*1.02+lvl*q.r*.62,un=1-clamp((stab==null?100:stab)/100,0,1),burst=live&&rnd()<un*.3?2.6:1;
  const n=Math.round((live?(2+26*lvl*lvl)*(.3+.7*Math.min(1,env)):2+7*lvl)*(crit?1.5:1)*(lod?.5:1)*(1-un*.5+rnd()*(.6+un))*burst);
  c.save();clip(c,q);c.clip();
  if(crit){const a=(live?.16+.3*Math.min(1,env):.14)*(e115-100)/50,gr=c.createRadialGradient(sx,sy,0,sx,sy,q.r*.7);gr.addColorStop(0,'rgba(120,200,255,'+a.toFixed(3)+')');gr.addColorStop(.5,'rgba(60,130,255,'+(a*.45).toFixed(3)+')');gr.addColorStop(1,'rgba(40,90,255,0)');c.globalAlpha=1;c.fillStyle=gr;c.fillRect(q.x-q.r,q.y-q.r,q.r*2,q.r*1.2)}
  for(let i=0;i<n;i++){const a=rnd()*6.2832,rr=q.r*(.05+1.15*Math.pow(rnd(),1.9)),x=sx+Math.cos(a)*rr,y=sy+Math.sin(a)*rr*.8,k=rnd(),cc=rnd(),col=cc<.46?'#7dffb4':cc<.82?'#6fb6ff':'#ffffff';
    c.globalAlpha=.55+.45*rnd();
    if(k<.76){const z=.9+rnd()*1.1;c.fillStyle=col;c.fillRect(x,y,z,z)}
    else if(k<.94){const b=rnd()*6.2832,l=3+rnd()*7;c.strokeStyle=col;c.lineWidth=.8;c.beginPath();c.moveTo(x,y);c.lineTo(x+Math.cos(b)*l,y+Math.sin(b)*l);c.stroke()}
    else{c.fillStyle=col;c.fillRect(x-1,y-1,2.4,2.4);c.globalAlpha*=.35;c.fillRect(x-2.2,y-2.2,4.8,4.8)}}
  c.restore()}
/* ===== end task IVT ===== */
