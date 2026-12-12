/* ===== task IVT: one touch engine for every instrument picture (Ilja, 12 Dec 2026) =====
   Every picture on the left of an instrument gets handles you can grab: they light up under the mouse, show a small
   number while you hover or drag, and move the same values as the knobs. One engine for all pictures:
   - no loop, timer, canvas or light of its own: the handles are painted in the picture's own drawIV pass (frame batch);
   - three listeners on the document; boxes are read only on a pointer event, never in a frame;
   - a picture registers with ivtReg(key,(I,w,h)=>[{id,x,y,c,tag(),set(I,x,y,dx,dy)}...]); `ro` = the picture already
     drags this handle itself (Plant), the engine only adds the hover light and the number.
   UI.ivtX=false switches it all off (the pictures behave as before). */
const IVT={reg:{},hov:null,drag:null,hold:null,t0:0};
const ivtHz=f=>f>=1000?(f/1000).toFixed(f>=10000?1:2)+' kHz':Math.round(f)+' Hz',ivtMs=s=>s>=1?s.toFixed(2)+' s':Math.round(s*1000)+' ms';
function ivtOn(){return UI.ivtX!==false}
function ivtReg(k,f){IVT.reg[k]=f;if(typeof PL2!=='undefined'&&PL2[k]&&!PL2[k]._ivt){const d=PL2[k],n=function(g,w,h,I){d.apply(this,arguments);ivtPaint(g,w,h,k,I)};n._ivt=1;PL2[k]=n}}
function ivtAt(cv,e){const f=IVT.reg[cv.dataset.k],t=curT();if(!f||!t||!t.inst)return null;const p=ivPt(e,cv),hs=f(t.inst,p.w,p.h);let b=null,bd=1e9;for(const h of hs){const d=Math.hypot(h.x-p.x,h.y-p.y);if(d<bd){bd=d;b=h}}return{t,I:t.inst,p,b,bd}}
function ivtCv(e){const cv=e.target&&e.target.closest&&e.target.closest('canvas.ivz');return cv&&IVT.reg[cv.dataset.k]&&fxin.contains(cv)&&ivtOn()?cv:null}
function ivtHov(n){const a=IVT.hov;if(a&&n&&a.cv===n.cv&&a.id===n.id)return;if(a&&a.cv.isConnected&&(!n||n.cv!==a.cv))a.cv.style.cursor='';if(n&&(!a||a.cv!==n.cv))n.cv.style.cursor='grab';IVT.hov=n;IVT.t0=performance.now()}
function ivtMove(e){const D=IVT.drag,cv=D.cv;if(!cv.isConnected){IVT.drag=null;return}const p=ivPt(e,cv);D.h.set(D.I,p.x,p.y,p.x-D.x0,p.y-D.y0);paintAll(fxin);changed(false)}
function ivtTag(g,w,h,x,y,txt,col){g.font='600 9px Inter,system-ui,sans-serif';const tw=g.measureText(txt).width+10,bx=clamp(x+11,2,w-tw-2),by=y-24<2?y+10:y-24;g.fillStyle='rgba(8,9,13,.9)';g.beginPath();g.roundRect(bx,by,tw,15,4);g.fill();g.strokeStyle=col;g.globalAlpha=.55;g.lineWidth=1;g.stroke();g.globalAlpha=1;g.fillStyle='#fff';g.textAlign='left';g.textBaseline='alphabetic';g.fillText(txt,bx+5,by+11)}
function ivtPaint(g,w,h,k,I){const f=IVT.reg[k];if(!f||!ivtOn())return;let hs;try{hs=f(I,w,h)}catch(e){return}const H=IVT.drag||IVT.hold||IVT.hov,mine=H&&H.k===k&&(H.I===I||k.startsWith('pl_')),act=mine?H.id:null,dr=mine&&!!(IVT.drag||IVT.hold),e=Math.min(1,(performance.now()-IVT.t0)/90);
  g.save();g.setLineDash([]);g.globalAlpha=1;g.lineJoin='round';
  for(const q of hs){const hot=q.id===act,col=q.c||'#fff';if(q.draw)q.draw(g,hot,dr);if(q.ro&&!hot)continue;const r=hot?4+2.5*e:3.4;
    if(hot){g.globalAlpha=dr?.3:.2;g.fillStyle=col;g.beginPath();g.arc(q.x,q.y,r+5*e,0,7);g.fill();g.globalAlpha=1}
    g.fillStyle=hot?col:'#0b0c11';g.beginPath();g.arc(q.x,q.y,r,0,7);g.fill();g.strokeStyle=hot?'#fff':col;g.lineWidth=hot?1.6:1.5;g.stroke();
    if(!hot){g.fillStyle=col;g.beginPath();g.arc(q.x,q.y,1.2,0,7);g.fill()}}
  if(act!=null){const q=hs.find(q=>q.id===act);if(q&&q.tag)ivtTag(g,w,h,q.x,q.y,q.tag(),q.c||'#fff')}
  g.restore()}
document.addEventListener('pointermove',e=>{if(IVT.drag){e.stopPropagation();ivtMove(e);return}if(e.buttons)return;const cv=ivtCv(e);if(!cv){if(IVT.hov)ivtHov(null);return}const a=ivtAt(cv,e);ivtHov(a&&a.b&&a.bd<13?{cv,k:cv.dataset.k,id:a.b.id,I:a.I}:null)},true);
document.addEventListener('pointerdown',e=>{if(e.button!==0)return;const cv=ivtCv(e);if(!cv)return;const a=ivtAt(cv,e);if(!a||!a.b)return;const n={cv,k:cv.dataset.k,id:a.b.id,I:a.I};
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
