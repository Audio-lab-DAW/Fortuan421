/* vVERSION (task WZ, Ilja 13 Dec 2026): warp right in the arrangement. Stage 1 of 4 (plan: /mnt/project-files/warp-arrange/magnifier-plan.md, by Fable).
   The Warp tool (W, or right-click a clip > Warp in the arrangement) opens a magnifier on an audio clip: its bars widen in place, the rest of the song
   squeezes to the left and right. The middle IS the normal view (V.x / V.ppb are set so the clip is wide), so every drawing, click and snap works
   unchanged there; the squeezed sides are two cached pictures pasted over the canvas, drawn again only after an edit or a vertical scroll.
   On the clip: top rail = grid (double-click = marker on the grid), bottom rail = the hits (double-click = marker on the nearest hit), drag a marker
   or a hit, right-click a marker removes it. A menu floats under the clip: warp mode, Snap, Quantize, Find hits, A/B, Done.
   Stage 2: it glides in and out (two snapshots, three image copies a frame). Stage 3: while a marker is dragged only the clip's box is drawn again,
   a time tag shows where the marker is, the waveform follows the drag at once (stage 4), and a thin line (its own small layer, moved by the compositor) runs through every track.
   No loop, timer, canvas element or observer of its own: frames come from the app's one loop, pictures through snapTo. UI.wzX=false: off. Off in Lightest. */
const WZ={org:new Map(),dft:new Map(),oc:null,hv:-1,sl:null,sh:false,mx:-1,my:-1,on:false,c:null,t:null,ba:0,bb:0,xa:0,xb:0,ps:1,pm:1,sv:null,vx:0,aw:0,L:null,R:null,side:null,sk:'',st:0,inSide:0,phs:null,bar:null,bk:'',menuC:null,ab:0,sel:new Set(),hsel:new Set(),box:null,hp:null,a:null,N:null,M:null,na:0,nb:0,line:null};
const WZMS=180,WZBARH=44;/* room kept under the clip for the warp bar */
function wzMotion(){return !(matchMedia&&matchMedia('(prefers-reduced-motion: reduce)').matches)&&!document.body.classList.contains('lvmL')}
function wzNat(){const sv=WZ.sv;return[X0+(WZ.ba-sv.x)*sv.ppb,X0+(WZ.bb-sv.x)*sv.ppb]}
const WZY='#ffd35a';
function wzOk(){return UI.wzX!==false&&!document.body.classList.contains('fxmin')}
function wzTrackOf(c){for(let i=0;i<S.tracks.length;i++)if(S.tracks[i].clips.includes(c))return i;return -1}
/* the geometry: worked out on entering and when the arrangement changes width */
function wzGeom(){const c=WZ.c,sv=WZ.sv;if(!c||!sv)return;const pa=barPos(c.start+1e-6),pz=barPos(c.start+c.len-1e-6);let ba=pa.start,bb=pz.start+pz.len;const span=Math.max(.25,bb-ba);
  /* Ilja 15 Dec: the warp view no longer zooms the clip. The view keeps its zoom; it only scrolls sideways when the clip is not fully in view. UI.wzZoom=true brings the magnifier back. */
  if(UI.wzZoom!==true){const pp=sv.ppb,vw=arrW/pp;let vx=sv.x;if(ba<vx||bb>vx+vw)vx=bb-ba<=vw?(ba+bb)/2-vw/2:ba-.04*vw;vx=Math.max(0,vx);const xa=X0+Math.max(0,(ba-vx)*pp),xb=Math.min(X0+arrW,X0+(bb-vx)*pp);
    Object.assign(WZ,{ba,bb,xa,xb,ps:pp,pm:pp,vx,id:1,aw:arrW,L:{x:vx,ppb:pp},R:{x:vx,ppb:pp}});return}
  WZ.id=0;
  let B0=sv.x,B1=sv.x+arrW/sv.ppb;if(ba<B0)B0=ba-span*.6;if(bb>B1)B1=bb+span*.6;
  let wm=Math.min(arrW*.6,span*600);if(span*sv.ppb>arrW*.6)wm=Math.min(arrW*.9,span*600,Math.max(wm,span*sv.ppb*1.4));
  let side=(ba-B0)+(B1-bb);if(side<=.01){B0=ba-span*.3;B1=bb+span*.3;side=span*.6}
  const ps=(arrW-wm)/side,xa=X0+(ba-B0)*ps,pm=wm/span;
  Object.assign(WZ,{ba,bb,xa,xb:xa+wm,ps,pm,vx:ba-(xa-X0)/pm,aw:arrW,L:{x:B0,ppb:ps},R:{x:bb-(xa+wm-X0)/ps,ppb:ps}})}
function wzEnter(c){if(!c||c.notes||!wzOk())return false;if(typeof OVW==='object'&&OVW.on)try{ovwLeave(null)}catch(e){}
  if(WZ.on&&WZ.c===c)return true;if(WZ.on&&WZ.c)wzPark(WZ.c);wzBegin(c);WZ.sel.clear();WZ.hsel.clear();wzHpClose();const was=WZ.on,sv=was?WZ.sv:{x:V.x,ppb:V.ppb,y:V.y},mo=!was&&wzMotion()&&!WZ.a&&UI.wzZoom===true;if(mo)WZ.N=snapTo(arr,WZ.N);
  if(!c.warp||!c.warp.on)warpToggle(c);WZ.on=true;WZ.c=c;WZ.sv=sv;WZ.sk='';WZ.phs=null;WZ.ab=0;selC=c.id;if(!was&&!play.on&&UI.wzPh!==false){pos=c.start}
  try{wrpOns(c);for(const t of S.tracks)for(const q of t.clips)if(q!==c&&!q.notes&&q.buf&&q.start<c.start+c.len+16&&q.start+q.len>c.start-16)wrpOns(q)}catch(e){}
  wzTall(c);wzLoop(c);wzGeom();V.ppb=WZ.pm;V.x=WZ.vx;UVT.force=1;dirty=true;document.body.classList.add('wzOn');wzBarMake();
  if(mo)try{drawArr(false);WZ.M=snapTo(arr,WZ.M);[WZ.na,WZ.nb]=wzNat();WZ.a={t0:performance.now(),from:0,to:1};if(WZ.bar)WZ.bar.hidden=true}catch(e){WZ.a=null}return true}
function wzLeave(){if(!WZ.on)return;const nd=WZ.c?wzPark(WZ.c):0;WZ.sl=null;WZ.oc=null;WZ.hv=-1;WZ.sel.clear();WZ.hsel.clear();wzHpClose();WZ.box=null;WZ.pvOn=0;WZ.pvV=null;const sv=WZ.sv,mo=wzMotion()&&!WZ.a&&!!sv&&!WZ.id;if(mo){WZ.M=snapTo(arr,WZ.M);[WZ.na,WZ.nb]=wzNat()}WZ.on=false;WZ.c=null;WZ.side=null;WZ.sk='';if(sv){V.x=sv.x;V.ppb=sv.ppb;if(sv.y!=null)V.y=sv.y}try{layoutRows();renderHeaders()}catch(e){}wzLoop(null);if(nd||WZ.dft.size)toast('Warp not applied: the clip plays as before. Open the warp view on it again to carry on, then press Apply.')
  if(mo)try{UVT.force=1;drawArr(false);WZ.N=snapTo(arr,WZ.N);WZ.a={t0:performance.now(),from:1,to:0}}catch(e){WZ.a=null}else WZ.a=null;wzLineHide();
  try{if(typeof PHL==='object'&&PHL.c)pxPhStop(PHL.c)}catch(e){}UVT.force=1;dirty=true;document.body.classList.remove('wzOn');if(WZ.bar)WZ.bar.hidden=true}
/* the view stays on the magnifier while it is open (zoom, follow and scroll code may try to move it) */
{const _cv=clampV;clampV=function(){if(WZ.inSide)return;const r=_cv.apply(this,arguments);if(WZ.on){if(!WZ.c||wzTrackOf(WZ.c)<0){wzLeave();return r}if(Math.abs(arrW-WZ.aw)>.5||WZ.cs!==WZ.c.start+'|'+WZ.c.len){WZ.cs=WZ.c.start+'|'+WZ.c.len;wzGeom();WZ.sk=''}V.ppb=WZ.pm;V.x=WZ.vx}return r}}
{const _pf=paFollowMoves;paFollowMoves=function(){if(WZ.on)return false;return _pf.apply(this,arguments)}}
{const _oe=ovwEnter;ovwEnter=function(){if(WZ.on)wzLeave();return _oe.apply(this,arguments)}}
/* the squeezed sides: lane A's own drawing (ovwBase) once per side with a swapped view, kept in one picture */
function wzSideKey(){const h=arr.height;return [V.y,V.th,arrW,X0,AY,arr.width,h,WZ.xa,WZ.xb,S.tracks.length,(typeof UNDO==='object'&&UNDO.length)||0,typeof TOTH==='number'?TOTH:0].join('|')}
function wzSides(){const d=(window.devicePixelRatio||1)*ZOOM,sv={x:V.x,ppb:V.ppb};WZ.inSide=1;const pr=PACR;
  try{for(const k of['L','R']){const v=WZ[k];V.x=v.x;V.ppb=v.ppb;const x0=k==='L'?0:WZ.xb,x1=k==='L'?WZ.xa:arr.width/d;PACR=[[x0-PACM,-1e5,x1+PACM,1e5]];ovwBase(false);PACR=null;
      if(k==='L')WZ.side=snapTo(arr,WZ.side);else{const g=WZ.side.getContext('2d');const sx=Math.floor(WZ.xb*d);g.drawImage(arr,sx,0,arr.width-sx,arr.height,sx,0,arr.width-sx,arr.height)}}}
  finally{V.x=sv.x;V.ppb=sv.ppb;WZ.inSide=0;PACR=pr}WZ.st=performance.now();UVT.base=null}
function wzBlit(){const g=arr.getContext('2d'),d=(window.devicePixelRatio||1)*ZOOM,S2=WZ.side;if(!S2)return;g.save();g.setTransform(1,0,0,1,0,0);
  const xa=Math.floor(WZ.xa*d),xb=Math.ceil(WZ.xb*d),H=arr.height;if(xa>0)g.drawImage(S2,0,0,xa,H,0,0,xa,H);if(xb<arr.width)g.drawImage(S2,xb,0,arr.width-xb,H,xb,0,arr.width-xb,H);
  g.setTransform(d,0,0,d,0,0);const ay=AY,hh=arr.height/d-AY;g.fillStyle='rgba(0,0,0,.30)';if(WZ.xa>X0)g.fillRect(X0,ay,WZ.xa-X0,hh);g.fillRect(WZ.xb,ay,arr.width/d-WZ.xb,hh);
  g.fillStyle='rgba(200,206,218,.32)';g.fillRect(WZ.xa-1,TY,1,arr.height/d-TY);g.fillRect(WZ.xb,TY,1,arr.height/d-TY);g.restore()}
/* the rails and markers on the magnified clip, drawn over it after each full drawing */
function wzStep(){const m=UI.wzSnap||'song';if(m==='t16')return 1/6;const n=+m;if(n>0)return n;return typeof dsA1Snap==='function'?dsA1Snap():.25}
function wzHitBeats(c){const O=WRPON.get(c.buf);if(!Array.isArray(O))return null;const P=c.warp&&c.warp.on?c.warp.pts:warpDefault(c),og=c.start-c.off,out=[];for(const s of O){const b=og+warpMap(P,s);if(b>=c.start-1e-6&&b<=c.start+c.len+1e-6)out.push(b)}return out}
/* hit suggestions (Ilja 13 Dec 20:00): Find hits no longer puts a marker on every hit. The hits show as small lines on the bottom rail, as many as
   the sensitivity slider lets through (c.warp.hs, 0..1, default .5: the stronger half); a double-click turns one into a marker, or all picked ones. */
const WZHS=new Map();
function wzScores(c){const O=WRPON.get(c.buf),B=BUFS.get(c.buf);if(!Array.isArray(O)||!B)return null;let e=WZHS.get(c.buf);if(e&&e.O===O)return e.v;
  const x=B.buf.getChannelData(0),sr=B.buf.sampleRate,a=Math.round(sr*.015),bw=Math.round(sr*.02),v=new Float32Array(O.length);
  for(let k=0;k<O.length;k++){const i=Math.round(O[k]*sr);let p=0,q=0;for(let j=i;j<i+a&&j<x.length;j+=2)p+=x[j]*x[j];for(let j=Math.max(0,i-bw);j<i-2;j+=2)q+=x[j]*x[j];v[k]=Math.sqrt(p/(a/2))/(Math.sqrt(q/(bw/2))+.003)*Math.sqrt(Math.sqrt(p/(a/2)))}
  if(WZHS.size>40)WZHS.clear();WZHS.set(c.buf,{O,v});return v}
function wzSens(c){const h=c&&c.warp&&c.warp.hs;return h==null?.5:h}
function wzSug(c){const O=WRPON.get(c.buf);if(!Array.isArray(O))return null;const v=wzScores(c);if(!v)return O;const k=wzSens(c),key=c.buf+'|'+k+'|'+O.length;if(WZ.sgK===key)return WZ.sgV;
  const n=Math.max(0,Math.round(O.length*k)),ord=[...v.keys()].sort((p,q)=>v[q]-v[p]).slice(0,n).sort((p,q)=>p-q),out=ord.map(i=>O[i]);WZ.sgK=key;WZ.sgV=out;return out}
function wzSugBeats(c){const O=wzSug(c);if(!O)return null;const P=c.warp&&c.warp.on?c.warp.pts:warpDefault(c),og=c.start-c.off,out=[];for(const s0 of O){const b=og+warpMap(P,s0);if(b>=c.start-1e-6&&b<=c.start+c.len+1e-6)out.push([s0,b])}return out}
function wzAddHits(c,L){const P=c.warp.pts;let n=0;pushUndo();for(const s0 of L){if(!(s0>P[0].s+.002&&s0<P[P.length-1].s-.002))continue;if(P.some(q=>Math.abs(q.s-s0)<.004))continue;let i=1;while(i<P.length-1&&P[i].s<s0)i++;const b=clamp(warpMap(P,s0),P[i-1].b+.001,P[i].b-.001);P.splice(i,0,{s:s0,b,hit:1});n++}
  if(!n)UNDO.pop();else{changed(false);dirty=true}return n}
function wzDeco(g){const c=WZ.c,i=wzTrackOf(c);if(i<0)return;const G=clipGeom(i,c);if(G.y>arr.height||G.y+G.h<AY||G.bh<30)return;const xb=b=>X0+(b-V.x)*V.ppb,P=c.warp&&c.warp.on?c.warp.pts:null,og=c.start-c.off;
  g.save();g.beginPath();g.rect(Math.max(G.x,WZ.xa),Math.max(G.y,AY),Math.min(G.x+G.w,WZ.xb)-Math.max(G.x,WZ.xa),G.h);g.clip();
  const ty=G.by,by=G.y+G.h-15;g.fillStyle='rgba(8,10,18,.55)';g.fillRect(G.x,ty,G.w,12);g.fillRect(G.x,by,G.w,15);
  const st=wzStep(),b0=Math.ceil((c.start-1e-6)/st)*st;for(let b=b0,n=0;b<=c.start+c.len+1e-6&&n<2000;b+=st,n++){const x=xb(b),beat=Math.abs(b-Math.round(b))<1e-6;g.fillStyle=beat?'rgba(255,255,255,.75)':'rgba(255,255,255,.35)';const r=beat?2:1.2;g.fillRect(x-r,ty+6-r,r*2,r*2)}
  const H=wzSugBeats(c);if(H){const spb=60/(S.bpm||120);g.globalAlpha=.62;for(const[s0,b]of H){if(WZ.hsel.has(s0))continue;const q=Math.round(b/st)*st,ms=(b-q)*spb*1000;g.fillStyle=Math.abs(ms)<8?'#7fe0a8':ms>0?'#ffa860':'#7cb8ff';g.fillRect(xb(b)-.75,by+6,1.5,7)}g.globalAlpha=1;g.fillStyle='#ffffff';for(const[s0,b]of H)if(WZ.hsel.has(s0))g.fillRect(xb(b)-1,by+2,2,12)}
  if(P){wzSelClean(c);for(let k=1;k<P.length-1;k++){const x=xb(og+P[k].b),sl=WZ.sel.has(P[k]);g.fillStyle=sl?'#ffffff':'rgba(255,214,90,.5)';g.fillRect(x-(sl?.75:.5),ty+12,sl?1.5:1,by-ty-12);g.fillStyle=sl?'#ffffff':'rgba(255,214,90,.85)';g.beginPath();g.moveTo(x-(sl?6:4.5),ty+12);g.lineTo(x+(sl?6:4.5),ty+12);g.lineTo(x,ty+(sl?20:18));g.closePath();g.fill();if(sl){g.strokeStyle=WZY;g.lineWidth=1.2;g.stroke()}}
    g.font='600 10px Inter, Arial, sans-serif';g.textAlign='center';const spb=60/(S.bpm||120);const mv=wzMoving(c,P);for(let k=1;k<P.length;k++){if(!mv||!(mv.has(P[k-1])||mv.has(P[k])))continue;const a=P[k-1],z=P[k],x0=xb(og+a.b),x1=xb(og+z.b);if(x1-x0<44)continue;const r=(z.s-a.s)/Math.max(1e-9,(z.b-a.b)*spb);if(Math.abs(r-1)<.005)continue;g.fillStyle='rgba(255,227,154,.85)';g.fillText(Math.round(r*100)+'%',(x0+x1)/2,ty+32)}g.textAlign='start'}
  if(P){const k=WZ.sl?WZ.sl.k:WZ.hv;if(k!=null&&k>=0&&k<P.length-1)wzSlDraw(g,P,k,xb,og,ty+12,by)}
  g.restore();if(WZ.box){const B=WZ.box,x0=Math.min(B.x0,B.x1),x1=Math.max(B.x0,B.x1);g.save();g.fillStyle='rgba(255,255,255,.08)';g.fillRect(x0,G.y,x1-x0,G.h);g.strokeStyle='rgba(255,255,255,.75)';g.setLineDash([4,3]);g.lineWidth=1;g.strokeRect(x0+.5,G.y+.5,x1-x0-1,G.h-1);g.restore()}WZ.G=G}
/* one glide frame: the sides come from the picture before (N), the middle from the picture after (M), their borders move from where the clip was to the magnifier */
function wzGlide(){const A=WZ.a,t=clamp((performance.now()-A.t0)/WZMS,0,1),k=1-Math.pow(1-t,3),e=A.from+(A.to-A.from)*k;if(t>=1){WZ.a=null;WZ.N&&(WZ.N.width=0);WZ.N=null;UVT.force=1;return false}
  const g=arr.getContext('2d'),d=(window.devicePixelRatio||1)*ZOOM,W=arr.width,H=arr.height,x0=Math.round(X0*d),cl=v=>clamp(v,x0,W);
  const na=cl(WZ.na*d),nb=cl(WZ.nb*d),fa=cl(WZ.xa*d),fb=cl(WZ.xb*d),la=Math.round(na+(fa-na)*e),lb=Math.round(nb+(fb-nb)*e);
  g.save();g.setTransform(1,0,0,1,0,0);if(WZ.M&&x0>0)g.drawImage(WZ.M,0,0,x0,H,0,0,x0,H);
  if(WZ.N&&na>x0&&la>x0)g.drawImage(WZ.N,x0,0,na-x0,H,x0,0,la-x0,H);if(WZ.M&&fb>fa&&lb>la)g.drawImage(WZ.M,fa,0,fb-fa,H,la,0,lb-la,H);if(WZ.N&&W>nb&&W>lb)g.drawImage(WZ.N,nb,0,W-nb,H,lb,0,W-lb,H);
  g.restore();dirty=true;return true}
/* stage 4: the waveform follows a marker drag at once. The source's own waveform (peaks and bands, already made) is laid out through the new
   warp points, 2000 columns, only for drawing (playback keeps the rendered copy); it stays until the worker's render of these points is back. */
function wzPrev(c){const B=BUFS.get(c.buf);if(!B||!c.warp)return null;const k=warpSig(c);if(WZ.pvK===k&&WZ.pvV)return WZ.pvV;
  const P=c.warp.pts,full=P[P.length-1].b,dur=P[P.length-1].s||B.buf.duration,N=2000,D=dsBands({buf:B.buf,peaks:B.peaks}),cols=new Int32Array(N);
  for(let i=0;i<N;i++)cols[i]=Math.floor(wrpInv(P,(i+.5)/N*full)/dur*1e6);
  const remap=(A,st)=>{const Ns=A.length/st,o=new Float32Array(N*st);for(let i=0;i<N;i++){const j=Math.min(Ns-1,Math.max(0,Math.floor(cols[i]/1e6*Ns)));for(let q=0;q<st;q++)o[i*st+q]=A[j*st+q]}return o};
  const pk=remap(B.peaks,2);if(B.peaks.ch)pk.ch=B.peaks.ch.map(a=>remap(a,2));let bd=null;
  if(D&&D.ch){bd={ok:true,ch:D.ch.map(a=>remap(a,3))};bd.mono=bd.ch.length===1?bd.ch[0]:bd.ch[0].map((v,i)=>Math.max(v,bd.ch[1][i]))}
  WZ.pvK=k;WZ.pvV={buf:B.buf,peaks:pk,full,wzB:bd};return WZ.pvV}
{const _sv=srcView;srcView=function(c){if(WZ.dr&&WZ.pvOn&&WZ.on&&c===WZ.c&&c.warp&&c.warp.on){if(WARPBUF.has(warpKey(c))&&!ad&&!WZ.sl){WZ.pvOn=0;WZ.pvV=null}else{const v=wzPrev(c);if(v)return v}}return _sv.apply(this,arguments)}}
{const _db=dsBands;dsBands=function(V0){if(V0&&V0.wzB!==undefined)return V0.wzB;return _db.apply(this,arguments)}}
/* stage 3: the dragged marker's time tag and the line through every track */
function wzLineShow(x){let L=WZ.line;if(!L||!L.isConnected){L=document.createElement('div');L.id='wzLine';L.setAttribute('aria-hidden','true');arr.after(L);WZ.line=L}
  const ts='translate3d('+(arr.offsetLeft+x)+'px,'+(arr.offsetTop+AY)+'px,0)';if(L.style.transform!==ts)L.style.transform=ts;const hh=Math.round(Math.min(arr.height/((window.devicePixelRatio||1)*ZOOM),AY+laneH)-AY)+'px';if(L.style.height!==hh)L.style.height=hh;if(L.hidden)L.hidden=false}
function wzLineHide(){if(WZ.line&&!WZ.line.hidden)WZ.line.hidden=true}
function wzTag(g,c,G){if(!ad||ad.c!==c||ad.k!=='wm'||ad.pt==null)return;const P=c.warp.pts,q=P[ad.pt];if(!q)return;if(ad.wzb0==null)ad.wzb0=q.b;const og=c.start-c.off,b=og+q.b,x=X0+(b-V.x)*V.ppb,bp=barPos(b+1e-9),ib=bp.inBar,six=Math.floor((ib-Math.floor(ib))*4+1e-6)+1;
  const ms=Math.round((q.b-ad.wzb0)*60/(S.bpm||120)*1000),t=(bp.bar+(typeof barPos(0).bar==='number'&&barPos(0).bar===0?1:0))+'.'+(Math.floor(ib+1e-9)+1)+'.'+six+'  ·  '+(ms>0?'+':ms<0?'−':'')+Math.abs(ms)+' ms';
  g.save();g.font='600 11px Inter, Arial, sans-serif';const tw=g.measureText(t).width+16,tx=Math.min(x+8,G.x+G.w-tw-4),ty=G.by+26;g.fillStyle='rgba(8,10,18,.88)';rr(g,tx,ty,tw,20,10);g.fill();g.strokeStyle=WZY;g.lineWidth=1;g.stroke();g.fillStyle='#ffe39a';g.fillText(t,tx+8,ty+14);g.restore();wzLineShow(x)}
/* the outermost drawing wrapper: the magnified view, then the two side pictures over it, then the rails */
{const _d=drawArr;drawArr=function(ph){if(WZ.a&&!WZ.inSide){if(ph&&!dirty)return _d.apply(this,arguments);if(wzGlide())return;if(!WZ.on){dirty=true;return _d.apply(this,arguments)}}
  if(!WZ.on||WZ.inSide)return _d.apply(this,arguments);if(ph)return _d.apply(this,arguments);
  if((WZ.sl||ad&&(ad.k==='wm'||ad.k==='wgrab')&&ad.c===WZ.c)&&WZ.G&&(WZ.side||WZ.id)&&UI.wzFast!==false){/* stage 3: only the clip's box */const G=WZ.G,g=arr.getContext('2d'),d=(window.devicePixelRatio||1)*ZOOM,on=UVT.on;
    g.save();g.setTransform(d,0,0,d,0,0);g.beginPath();g.rect(Math.max(G.x-2,WZ.xa),Math.max(G.y-2,AY),Math.min(G.w+4,WZ.xb-Math.max(G.x-2,WZ.xa)),G.h+4);g.clip();PACR=[[G.x-PACM,G.y-PACM,G.x+G.w+PACM,G.y+G.h+PACM]];UVT.on=false;
    if((WZ.sl?WZ.sl.pushed:ad.pushed)&&UI.wzLive!==false)WZ.pvOn=1;WZ.dr=1;let r;try{r=_d.apply(this,arguments)}finally{WZ.dr=0;UVT.on=on;PACR=null;g.restore()}try{g.save();g.setTransform(d,0,0,d,0,0);wzDeco(g);wzTag(g,WZ.c,G);g.restore()}catch(e){console.error('task WZ',e)}UVT.base=null;return r}
  if(!ad)wzLineHide();
  const k=wzSideKey(),now=performance.now();if(WZ.id){WZ.side=null;WZ.sk=k}else if(!WZ.side||(k!==WZ.sk&&!ad&&now-WZ.st>120)){WZ.sk=k;try{wzSides()}catch(e){console.error('task WZ sides',e);WZ.side=null}}else if(k!==WZ.sk)dirty=true;
  UVT.force=1;WZ.dr=1;let r;try{r=_d.apply(this,arguments)}finally{WZ.dr=0}if(!WZ.on)return r;
  try{const d=(window.devicePixelRatio||1)*ZOOM,g=arr.getContext('2d');g.save();g.setTransform(d,0,0,d,0,0);wzDeco(g);if(WZ.G)wzTag(g,WZ.c,WZ.G);g.restore();wzBlit();wzBarPlace()}catch(e){console.error('task WZ',e)}return r}}
/* the playhead: in a squeezed side it is placed with that side's scale; at a border the compositor glide starts again at the new speed */
{const _ph=arrPH;arrPH=function(){if(!WZ.on||WZ.inSide)return _ph.apply(this,arguments);const p=curDisp(),s=p<WZ.ba?'L':p>WZ.bb?'R':null;
  if(s!==WZ.phs){WZ.phs=s;try{if(typeof PHL==='object'&&PHL.c)pxPhStop(PHL.c)}catch(e){}}if(!s)return _ph.apply(this,arguments);
  const sv={x:V.x,ppb:V.ppb},v=WZ[s];V.x=v.x;V.ppb=v.ppb;WZ.inSide=1;try{return _ph.apply(this,arguments)}finally{V.x=sv.x;V.ppb=sv.ppb;WZ.inSide=0}}}
/* on the magnified clip the whole height grabs markers and hits (edges still resize) */
{const _ah=arrHit;arrHit=function(x,y){const H=_ah.apply(this,arguments);if(!WZ.on||WZ.inSide||!H.c||H.c!==WZ.c||!H.c.warp||!H.c.warp.on)return H;
  if(x<WZ.xa||x>WZ.xb)return H;if(H.zone==='res'||H.zone==='resl'||H.zone==='fi'||H.zone==='fo'||H.zone==='envpt'||H.zone==='envline')return H;
  const q=warpMarkerAt(H.c,H.G,x);H.zone=q>=0?'wm':'wstrip';H.pt=q>=0?q:null;return H}}
/* where a marker lands while it is dragged: the Snap menu of the floating bar (song grid, a fixed grid, hits on other tracks, or free) */
function wzOtherHits(){const out=[];if(!WZ.c)return out;for(const t of S.tracks)for(const q of t.clips){if(q===WZ.c||q.notes||!q.buf||q.start>WZ.bb||q.start+q.len<WZ.ba)continue;const H=wzHitBeats(q);if(H)for(const b of H)if(b>=WZ.ba-1&&b<=WZ.bb+1)out.push(b)}return out.sort((a,b)=>a-b)}
function wzSnapB(c,b,e,og){if(!WZ.on||c!==WZ.c)return UI.wrpX!==false?snapA(b,e.altKey)-og:snapA(b,e.altKey);
  const m=UI.wzSnap||'song';if(e.metaKey||e.altKey||m==='free')return b-og;
  if(m==='hits'||UI.wzHits!==false){if(!ad||!ad.wzoh){if(ad)ad.wzoh=wzOtherHits()}const L=ad&&ad.wzoh||[];let best=null,bd=8/V.ppb;for(const h of L){const dd=Math.abs(h-b);if(dd<bd){bd=dd;best=h}}if(best!=null)return best-og;if(m==='hits')return b-og}
  if(m==='song')return snapA(b,false)-og;const st=wzStep();return Math.round(b/st)*st-og}
/* several markers at once (Ilja 13 Dec 19:59): click picks one, ⌘/Ctrl-click or a Shift-click adds or takes away, a box (drag on the grid rail,
   Shift-drag on the clip, or the usual right-drag range) picks all inside; Delete / Backspace or a right-click on a picked marker removes them all;
   dragging a picked marker moves all picked markers together (they keep their spacing and never pass an unpicked marker). */
function wzSelClean(c){if(!WZ.sel.size)return;const P=c&&c.warp&&c.warp.pts;for(const q of[...WZ.sel])if(!P||!P.includes(q)||q===P[0]||q===P[P.length-1])WZ.sel.delete(q)}
function wzSelIn(c,b0,b1,add){const P=c.warp.pts,og=c.start-c.off;if(!add)WZ.sel.clear();for(let k=1;k<P.length-1;k++){const b=og+P[k].b;if(b>=b0-1e-6&&b<=b1+1e-6)WZ.sel.add(P[k])}dirty=true}
function wzSelDel(c){wzSelClean(c);if(!WZ.sel.size)return false;pushUndo();c.warp.pts=c.warp.pts.filter(q=>!WZ.sel.has(q));const n=WZ.sel.size;WZ.sel.clear();changed(false);dirty=true;toast(n===1?'Marker removed.':n+' markers removed.');return true}
function wzGroup(c,P,i,b,e,og){const q=P[i];if(!WZ.on||c!==WZ.c||WZ.sel.size<2||!WZ.sel.has(q))return false;
  if(!ad.wzO){ad.wzO=new Map(P.map(p=>[p,p.b]))}const O=ad.wzO;let d=wzSnapB(c,b,e,og)-O.get(q);
  for(let k=1;k<P.length-1;k++){if(!WZ.sel.has(P[k]))continue;const prev=P[k-1],next=P[k+1];if(!WZ.sel.has(prev))d=Math.max(d,O.get(prev)+.001-O.get(P[k]));if(!WZ.sel.has(next))d=Math.min(d,O.get(next)-.001-O.get(P[k]))}
  for(let k=1;k<P.length-1;k++)if(WZ.sel.has(P[k]))P[k].b=O.get(P[k])+d;return true}
addEventListener('pointerdown',e=>{if(!WZ.on||e.target!==arr||e.button!==0||!WZ.c)return;const{x,y}=arrPt(e);if(x<WZ.xa||x>WZ.xb)return;const H=arrHit(x,y),c=WZ.c;if(H.c&&H.c!==c&&!H.c.notes&&H.c.buf){WZ.oc={c:H.c,x,y};return}if(H.c!==c||!c.warp||!c.warp.on)return;
  if(H.zone==='wm'){const q=c.warp.pts[H.pt];if(e.metaKey||e.ctrlKey){if(WZ.sel.has(q))WZ.sel.delete(q);else WZ.sel.add(q);dirty=true;e.preventDefault();e.stopImmediatePropagation();return}
    if(e.shiftKey){WZ.shq={q,x,y};return}if(!WZ.sel.has(q)){WZ.sel.clear();WZ.sel.add(q);dirty=true}return}
  if(H.zone!=='wstrip')return;const G=H.G,rail=y>=G.y+G.h-16;if(e.shiftKey&&!rail&&y>=G.by+12){if(wzSlStart(c,x,e)){e.preventDefault();e.stopImmediatePropagation()}return}
  if(y<G.by+12||rail){WZ.box={x0:x,x1:x,add:e.shiftKey||e.metaKey||e.ctrlKey,id:e.pointerId,h:rail};try{arr.setPointerCapture(e.pointerId)}catch(_){}e.preventDefault();e.stopImmediatePropagation();dirty=true;return}
  WZ.clk={x,y}},true);
addEventListener('pointermove',e=>{if(!WZ.box||!WZ.on)return;const{x}=arrPt(e);WZ.box.x1=clamp(x,WZ.xa,WZ.xb);dirty=true;e.stopImmediatePropagation()},true);
addEventListener('pointerup',e=>{if(!WZ.on||!WZ.c){WZ.box=null;return}const c=WZ.c,{x,y}=arrPt(e);if(WZ.oc){const O=WZ.oc;WZ.oc=null;if(Math.hypot(x-O.x,y-O.y)<3){const q=O.c;setTimeout(()=>{if(WZ.on)wzEnter(q);dirty=true},0)}return}
  if(WZ.box){const B=WZ.box;WZ.box=null;const bx=v=>V.x+(v-X0)/V.ppb,b0=bx(Math.min(B.x0,B.x1)),b1=bx(Math.max(B.x0,B.x1));
    if(B.h){if(!B.add){WZ.pc={t:performance.now(),h:new Set(WZ.hsel)};WZ.hsel.clear()}if(Math.abs(B.x1-B.x0)>=3){for(const[s0,b]of wzSugBeats(c)||[])if(b>=b0&&b<=b1)WZ.hsel.add(s0)}}
    else if(Math.abs(B.x1-B.x0)>=3)wzSelIn(c,b0,b1,B.add);else if(!B.add){WZ.sel.clear()}dirty=true;e.stopImmediatePropagation();return}
  if(WZ.shq){const S2=WZ.shq;WZ.shq=null;if(Math.hypot(x-S2.x,y-S2.y)<3){if(WZ.sel.has(S2.q))WZ.sel.delete(S2.q);else WZ.sel.add(S2.q);dirty=true}}
  if(WZ.clk){const K=WZ.clk;WZ.clk=null;if(Math.hypot(x-K.x,y-K.y)<3&&(WZ.sel.size||WZ.hsel.size)){WZ.pc={t:performance.now(),h:new Set(WZ.hsel)};WZ.sel.clear();WZ.hsel.clear();dirty=true}}},true);
/* the usual right-drag range over the magnified clip picks its markers instead of a range */
addEventListener('pointerup',e=>{if(!WZ.on||!WZ.c||e.button!==2)return;setTimeout(()=>{const R2=SELR,c=WZ.c;if(!R2||!c||rsNarrow(R2))return;const i=wzTrackOf(c);if(i<Math.min(R2.r0,R2.r1)||i>Math.max(R2.r0,R2.r1))return;
  if(R2.b1<c.start||R2.b0>c.start+c.len)return;wzSelIn(c,Math.max(R2.b0,WZ.ba),Math.min(R2.b1,WZ.bb),e.shiftKey);SELR=null;dirty=true},0)});
arr.addEventListener('contextmenu',e=>{if(!WZ.on||!WZ.c||(RS&&!RS.fake))return;const{x,y}=arrPt(e);const H=arrHit(x,y);if(H.c!==WZ.c||H.zone!=='wm')return;const q=WZ.c.warp.pts[H.pt];if(!WZ.sel.has(q)||WZ.sel.size<2)return;e.preventDefault();e.stopImmediatePropagation();wzSelDel(WZ.c)},true);
addEventListener('keydown',e=>{if(!WZ.on||!WZ.c||!WZ.sel.size||(e.key!=='Delete'&&e.key!=='Backspace'))return;const tg=e.target;if(tg&&(tg.tagName==='INPUT'||tg.tagName==='TEXTAREA'||tg.isContentEditable))return;if(document.querySelector('.ctxm'))return;e.preventDefault();e.stopImmediatePropagation();wzSelDel(WZ.c)},true);
/* round 4 (Ilja 13 Dec 20:06-20:09): edits are a draft per clip until Apply; another audio clip can be picked while open; the track grows taller */
function wzSig(w){return JSON.stringify(w||null)}
function wzBegin(c){const now=wzSig(c.warp);if(!WZ.org.has(c.id)||(!WZ.dft.has(c.id)&&WZ.org.get(c.id)!==now))WZ.org.set(c.id,now);
  if(WZ.dft.has(c.id)){if(WZ.org.get(c.id)===now)c.warp=JSON.parse(WZ.dft.get(c.id));WZ.dft.delete(c.id);changed(false)}}
function wzPark(c){const o=WZ.org.get(c.id),now=wzSig(c.warp);if(o==null||o===now)return 0;WZ.dft.set(c.id,now);const w=JSON.parse(o);if(w)c.warp=w;else delete c.warp;changed(false);dirty=true;return 1}
function wzClipById(id){for(const t of S.tracks)for(const q of t.clips)if(q.id===id)return q;return null}
function wzApply(){const c=WZ.c;if(!c)return;const n=WZ.dft.size+1,ch=WZ.dft.size||WZ.org.get(c.id)!==wzSig(c.warp);if(!ch){toast('Nothing new to apply.');return}pushUndo();
  for(const[id,w]of WZ.dft){const q=wzClipById(id);if(q){q.warp=JSON.parse(w);WZ.org.set(id,w)}}WZ.dft.clear();WZ.org.set(c.id,wzSig(c.warp));changed(false);dirty=true;WZ.bk='';wzBarPaint();toast(n>1?'Warp applied on '+n+' clips.':'Warp applied.')}
function wzMoving(c,P){if(WZ.sl&&WZ.sl.pushed)return new Set(WZ.sl.M.map(i=>P[i]));if(ad&&ad.c===c&&ad.k==='wm'&&ad.pt!=null&&P[ad.pt]){return WZ.sel.size>1&&WZ.sel.has(P[ad.pt])?WZ.sel:new Set([P[ad.pt]])}return null}
function wzBeatTxt(d){const n=Math.round(d*16);if(n>0&&Math.abs(d*16-n)<.02){let a=n,b=16;while(a%2===0&&b>1){a/=2;b/=2}return b===1?a+(a===1?' beat':' beats'):a+'/'+b}return d.toFixed(2)+' beat'}
function wzTall(c){WZ.t=S.tracks[wzTrackOf(c)]||null;try{layoutRows();renderHeaders();const i=wzTrackOf(c);if(i>=0&&typeof laneH==='number'&&laneH>0){const top=TRY[i]-V.y,h=lgzTh(i);if(top+h+WZBARH>laneH-8)V.y+=top+h+WZBARH-laneH+8;if(TRY[i]-V.y<0)V.y=TRY[i]}}catch(e){}}
{const _lz=lgzTh;lgzTh=function(x){const b=_lz.apply(this,arguments);if(!WZ.on||!WZ.t||UI.wzTall===false)return b;const t=typeof x==='number'?S.tracks[x]:x;if(t!==WZ.t)return b;return Math.max(b,Math.round(Math.min(Math.max(V.th*2.2,240),Math.max(V.th,(laneH>0?laneH:600)*.6),440)))}}
/* the loop follows the clip being warped and goes back to how it was on close (Ilja 13 Dec 20:16) */
function wzLoop(c){if(UI.wzLoop===false)return;if(c){if(!WZ.lp)WZ.lp={on:!!S.loop,r:S.loopRange?Object.assign({},S.loopRange):null};S.loopRange={a:c.start,b:c.start+c.len};S.loop=true}
  else{if(!WZ.lp)return;S.loop=WZ.lp.on;S.loopRange=WZ.lp.r;WZ.lp=null}if(play.on){play.la=loopA();play.lb=loopB();play.lo=!!S.loop;play.past=false}try{syncTransportUI()}catch(e){}changed(false);dirty=true}
/* clip menu (Ilja 13 Dec 20:15): the Warp row opens the warp view; its switch on the right turns warp on or off without opening it */
if(typeof smhWarpItem==='function'){const _wi=smhWarpItem;smhWarpItem=function(c){const r=_wi.apply(this,arguments);if(!c||c.notes||!c.buf||!wzOk())return r;const on=!!(c.warp&&c.warp.on);
  return{label:'Warp',ic:r.ic,sw:true,check:on,tint:on,wzSw:c,sub:on?'Open the warp view · the switch turns warp off':'Open the warp view · the switch only turns warp on',act:()=>wzEnter(c)}}}
ctxm.addEventListener('click',e=>{const sw=e.target.closest&&e.target.closest('.swt');if(!sw)return;const b=sw.closest('button[data-i]'),it=b&&Array.isArray(MENU)?MENU[+b.dataset.i]:null;if(!it||!it.wzSw)return;
  e.preventDefault();e.stopImmediatePropagation();const c=it.wzSw;if(c.warp&&c.warp.on){if(WZ.on&&WZ.c===c)wzLeave();if(c.warp&&c.warp.on)warpToggle(c)}else warpToggle(c);
  const on=!!(c.warp&&c.warp.on);it.check=on;sw.classList.toggle('on',on);b.classList.toggle('ovtint',on);b.setAttribute('aria-checked',on);dirty=true},true);
/* Cmd/Ctrl-Z inside the warp view (Ilja 13 Dec 20:14): undo swaps in new clip objects, so the open clip is found again by id and the view stays */
{const _rs=restore;restore=function(){const id=WZ.on&&WZ.c?WZ.c.id:null;const r=_rs.apply(this,arguments);if(id!=null){const q=wzClipById(id);WZ.sel.clear();WZ.hsel.clear();WZ.sl=null;WZ.oc=null;WZ.box=null;WZ.pvOn=0;WZ.pvV=null;WZ.sk='';
  if(q&&!q.notes){WZ.c=q;WZ.t=S.tracks[wzTrackOf(q)]||null;if(!q.warp||!q.warp.on){if(q.warp)q.warp.on=true;else warpToggle(q)}try{layoutRows();renderHeaders()}catch(e){}WZ.bk='';wzBarPaint()}else{WZ.c=null;WZ.org.delete(id);WZ.on=true;wzLeave()}dirty=true}return r}}
/* Shift between two markers (Ilja 13 Dec 20:03): the piece lights up with arrows; dragging slides that piece, both its markers, left or right */
function wzSegAt(c,x){const P=c.warp.pts,b=V.x+(x-X0)/V.ppb-(c.start-c.off);for(let k=0;k<P.length-1;k++)if(b>=P[k].b&&b<P[k+1].b)return k;return -1}
function wzSlIdx(P,k){return[k,k+1].filter(i=>i>0&&i<P.length-1)}
function wzSlStart(c,x,e){const k=wzSegAt(c,x),P=c.warp.pts;if(k<0)return false;const M=wzSlIdx(P,k);if(!M.length){toast('Add a marker first, then Shift-drag between markers to slide that piece.');return true}
  WZ.sl={k,M,x0:x,o:M.map(i=>P[i].b),id:e.pointerId,pushed:0};WZ.hv=-1;try{arr.setPointerCapture(e.pointerId)}catch(_){}arr.style.cursor='grabbing';dirty=true;return true}
function wzSlMove(c,x,e){const L=WZ.sl,P=c.warp.pts,og=c.start-c.off;if(!L.pushed){if(Math.abs(x-L.x0)<2)return;pushUndo();L.pushed=1}
  let d=wzSnapB(c,og+L.o[0]+(x-L.x0)/V.ppb,e,og)-L.o[0];const a=L.M[0],z=L.M[L.M.length-1];d=clamp(d,P[a-1].b+.001-L.o[0],P[z+1].b-.001-L.o[L.o.length-1]);L.M.forEach((i,n)=>{P[i].b=L.o[n]+d});dirty=true}
function wzSlDraw(g,P,k,xb,og,y0,y1){const x0=xb(og+P[k].b),x1=xb(og+P[k+1].b),w=x1-x0;if(w<6)return;const L=WZ.sl;
  if(L&&L.pushed){const d=P[L.M[0]].b-L.o[0];g.save();g.strokeStyle='rgba(255,255,255,.5)';g.setLineDash([3,3]);g.lineWidth=1;g.beginPath();for(const o of L.o){const ox=xb(og+o)+.5;g.moveTo(ox,y0);g.lineTo(ox,y1)}g.stroke();g.setLineDash([]);
    const ox=xb(og+L.o[0]),nx=xb(og+P[L.M[0]].b),ay=y0+8;if(Math.abs(nx-ox)>2){g.strokeStyle='rgba(255,214,90,.95)';g.lineWidth=2;g.beginPath();g.moveTo(ox,ay);g.lineTo(nx,ay);g.stroke();const dr=Math.sign(nx-ox);g.fillStyle='rgba(255,214,90,.95)';g.beginPath();g.moveTo(nx+dr*5,ay);g.lineTo(nx-dr*2,ay-5);g.lineTo(nx-dr*2,ay+5);g.closePath();g.fill()}
    const ms=Math.round(d*60/(S.bpm||120)*1000),t=(d>=0?'▶ +':'◀ −')+wzBeatTxt(Math.abs(d))+'  ·  '+(ms>=0?'+':'−')+Math.abs(ms)+' ms';g.font='600 11px Inter, Arial, sans-serif';const tw=g.measureText(t).width+16,tx=clamp((x0+x1)/2-tw/2,WZ.xa+4,WZ.xb-tw-4),tyy=ay+8;
    g.fillStyle='rgba(8,10,18,.88)';rr(g,tx,tyy,tw,20,10);g.fill();g.fillStyle='#ffe39a';g.fillText(t,tx+8,tyy+14);g.restore()}g.fillStyle=WZ.sl?'rgba(255,214,90,.16)':'rgba(255,214,90,.09)';g.fillRect(x0,y0,w,y1-y0);
  const cx=(x0+x1)/2,cy=(y0+y1)/2,a=Math.min(9,w/5);g.fillStyle='rgba(255,255,255,.92)';g.beginPath();g.moveTo(cx-a-3,cy);g.lineTo(cx-3,cy-a*.7);g.lineTo(cx-3,cy+a*.7);g.closePath();g.moveTo(cx+a+3,cy);g.lineTo(cx+3,cy-a*.7);g.lineTo(cx+3,cy+a*.7);g.closePath();g.fill()}
function wzHover(){const c=WZ.c;let k=-1;if(WZ.on&&c&&c.warp&&c.warp.on&&WZ.sh&&!WZ.sl&&!ad&&WZ.mx>=WZ.xa&&WZ.mx<=WZ.xb){const H=arrHit(WZ.mx,WZ.my);if(H.c===c&&H.zone==='wstrip'&&WZ.my>=H.G.by+12&&WZ.my<H.G.y+H.G.h-16)k=wzSegAt(c,WZ.mx)}
  if(k!==WZ.hv){WZ.hv=k;dirty=true;if(k<0)arr.style.cursor=''}if(k>=0)arr.style.cursor='ew-resize'}
addEventListener('pointermove',e=>{if(!WZ.on)return;if(WZ.sl){if(e.pointerId===WZ.sl.id){wzSlMove(WZ.c,arrPt(e).x,e);e.stopImmediatePropagation()}return}if(e.target!==arr){if(WZ.hv>=0){WZ.hv=-1;dirty=true}return}const p=arrPt(e);WZ.mx=p.x;WZ.my=p.y;WZ.sh=e.shiftKey;if(WZ.sh||WZ.hv>=0)wzHover()});
addEventListener('pointerup',e=>{if(!WZ.sl)return;const L=WZ.sl;WZ.sl=null;arr.style.cursor='';if(L.pushed&&WZ.c)changed(false);dirty=true;e.stopImmediatePropagation()},true);
addEventListener('keydown',e=>{if(e.key==='Shift'&&WZ.on&&!e.repeat){WZ.sh=true;wzHover()}},true);
addEventListener('keyup',e=>{if(e.key==='Shift'&&WZ.on){WZ.sh=false;wzHover()}},true);
/* double-click: top half = a marker on the grid, bottom half = a marker on the nearest hit */
function wzAddAt(c,G,x,y){const P=c.warp.pts,og=c.start-c.off;let s,b;/* the first click of a double-click cleared the picked hits: bring them back */if(!WZ.hsel.size&&WZ.pc&&performance.now()-WZ.pc.t<600)WZ.hsel=WZ.pc.h;WZ.pc=null;
  if(y<G.by+(G.y+G.h-G.by)/2){const sb=V.x+(x-X0)/V.ppb,gb=(UI.wzSnap||'song')==='song'?snapA(sb,false):Math.round(sb/wzStep())*wzStep();b=gb-og;s=wrpInv(P,b);}
  else{const O=wzSug(c);if(!Array.isArray(O)||!O.length){toast(Array.isArray(O)?'No hits at this sensitivity. Raise it under Find hits.':'The hits of this clip are still being found. Try again in a moment.');wrpOns(c);return}const sx=wrpInv(P,c.off+(x-G.x)/V.ppb);let bd=1e9;for(const o of O){const dd=Math.abs(o-sx);if(dd<bd){bd=dd;s=o}}
    if(WZ.hsel.size&&WZ.hsel.has(s)){const n=wzAddHits(c,[...WZ.hsel]);WZ.hsel.clear();if(n>1)toast(n+' markers added on the picked hits.');return}b=warpMap(P,s)}
  if(!(s>P[0].s+.002&&s<P[P.length-1].s-.002))return;for(const q of P)if(Math.abs(q.s-s)<.004||Math.abs(q.b-b)<.002)return;
  let i=1;while(i<P.length-1&&P[i].s<s)i++;const lo=P[i-1].b+.001,hi=P[i].b-.001;b=clamp(b,lo,hi);pushUndo();const nq={s,b};if(y>=G.by+(G.y+G.h-G.by)/2)nq.hit=1;P.splice(i,0,nq);changed(false);dirty=true}
arr.addEventListener('dblclick',e=>{if(!WZ.on||!WZ.c)return;const{x,y}=arrPt(e);if(x<WZ.xa||x>WZ.xb)return;const H=arrHit(x,y);if(H.c!==WZ.c||!WZ.c.warp||!WZ.c.warp.on)return;if(H.zone!=='wstrip')return;e.preventDefault();e.stopImmediatePropagation();wzAddAt(WZ.c,H.G,x,y)},true);
/* a press on a squeezed side: on an audio clip the magnifier moves there, anywhere else it closes (stage 4 makes the sides fully clickable) */
function wzSide(e,x,y){const s=x<WZ.xa?'L':'R',v=WZ[s],sv={x:V.x,ppb:V.ppb};let H=null;V.x=v.x;V.ppb=v.ppb;WZ.inSide=1;try{H=arrHit(x,y)}finally{V.x=sv.x;V.ppb=sv.ppb;WZ.inSide=0}
  if(H&&H.c&&!H.c.notes&&H.c.buf)wzEnter(H.c);else wzLeave();dirty=true}
addEventListener('pointerdown',e=>{if(!WZ.on||e.target!==arr||e.button!==0)return;const{x,y}=arrPt(e);if(x<X0||y<TY||(x>=WZ.xa&&x<=WZ.xb))return;e.preventDefault();e.stopImmediatePropagation();wzSide(e,x,y)},true);
/* Esc closes; a sideways scroll or a zoom closes first and then acts as usual */
addEventListener('keydown',e=>{if(!WZ.on||e.key!=='Escape'||document.querySelector('.ctxm'))return;const tg=e.target;if(tg&&(tg.tagName==='INPUT'||tg.tagName==='TEXTAREA'))return;e.preventDefault();e.stopImmediatePropagation();if(WZ.sel.size||WZ.hsel.size){WZ.sel.clear();WZ.hsel.clear();dirty=true;return}wzLeave()},true);
addEventListener('wheel',e=>{if(!WZ.on||e.target!==arr)return;if(e.ctrlKey||e.metaKey||e.altKey||e.shiftKey||Math.abs(e.deltaX)>Math.abs(e.deltaY))wzLeave()},{capture:true,passive:true});
/* the Warp tool in the left-click tool list (and W) */
try{if(UI.wzX!==false&&!LGT.tools.some(o=>o[0]==='warp'))LGT.tools.splice(LGT.tools.length,0,['warp','Warp','Click an audio clip: its bars widen in place, drag its hits (W)','M2 3v10M14 3v10M5 8h6M5 8l2-2M5 8l2 2M11 8l-2-2M11 8l-2 2'])}catch(e){}
{const _la=lgtAct;lgtAct=function(tool,e,x,y){if(tool!=='warp')return _la.apply(this,arguments);if(WZ.on&&(x<WZ.xa||x>WZ.xb)){wzSide(e,x,y);return true}
  const H=arrHit(x,y);if(H&&H.c&&!H.c.notes&&H.c.buf&&H.c!==WZ.c){wzEnter(H.c);return true}return false}}
function wzKey(){if(UI.wzX===false)return;const on=lgtCur('l')==='warp';if(on){lgtSet('l','pointer');wzLeave();return}lgtSet('l','warp');let c=null;for(const t of S.tracks)for(const q of t.clips)if(q.id===selC)c=q;if(c&&!c.notes&&c.buf)wzEnter(c)}
try{if(UI.wzX!==false){SCA.push({id:'wz.tool',g:'edit',l:'Warp tool: widen an audio clip in place and drag its hits',d:'W',ic:'M2 3v10M14 3v10M5 8h6',run:wzKey});SCM.set('wz.tool',SCA[SCA.length-1])}}catch(e){}
/* right-click a clip: Warp in the arrangement, first in the warp list */
{const _cm=clipMenu;clipMenu=function(x,y,t,c){WZ.menuC=c;try{return _cm.apply(this,arguments)}finally{WZ.menuC=null}}}
{const _ws=ovWarpSub;ovWarpSub=function(L){const c=WZ.menuC;if(c&&!c.notes&&c.buf&&wzOk()&&Array.isArray(L)&&L.length)L=[L[0],{label:'Warp in the arrangement',key:'W',sub:'its bars widen in place: drag the hits, double-click to add markers',act:()=>wzEnter(c)},...L.slice(1)];return _ws.call(this,L)}}
/* Find hits: a small panel under the bar with the sensitivity slider (suggestions change live) and 'Make markers on all' */
function wzHpClose(){if(WZ.hp)WZ.hp.hidden=true}
function wzHpOpen(c){if(WZ.hp&&!WZ.hp.hidden){wzHpClose();return}wrpOns(c);let P=WZ.hp;if(!P||!P.isConnected){P=document.createElement('div');P.id='wzHits';P.innerHTML='<b>Hit sensitivity</b><input type="range" min="0" max="100" step="1" aria-label="Hit sensitivity"><span class="n"></span><button type="button" data-a="all">Make markers on all</button><button type="button" data-a="x" aria-label="Close">✕</button><small>Double-click a line at the bottom (or a picked group) to make markers. Drag along the bottom rail to pick several.</small>';
    P.addEventListener('pointerdown',e=>e.stopPropagation());const I=P.querySelector('input');I.addEventListener('input',()=>{const cc=WZ.c;if(!cc||!cc.warp)return;cc.warp.hs=+I.value/100;WZ.hsel.clear();wzHpCount();dirty=true});I.addEventListener('change',()=>{try{changed(false)}catch(e){}});
    P.addEventListener('click',e=>{const k=e.target.closest('[data-a]');if(!k)return;e.stopPropagation();if(k.dataset.a==='x'){wzHpClose();return}const cc=WZ.c,L=cc&&wzSug(cc);if(!L){toast('The hits of this clip are still being found. Try again in a moment.');return}const n=wzAddHits(cc,L);toast(n?n+' markers added.':'Every hit already has a marker.')});arr.after(P);WZ.hp=P}
  P.querySelector('input').value=Math.round(wzSens(c)*100);P.hidden=false;wzHpCount();wzBarPlace()}
function wzHpCount(){const P=WZ.hp,c=WZ.c;if(!P||P.hidden||!c)return;const L=wzSug(c),O=WRPON.get(c.buf);P.querySelector('.n').textContent=L?L.length+' of '+(Array.isArray(O)?O.length:0)+' hits':'finding hits…'}
/* the floating bar under the clip */
function wzBarMake(){if(WZ.bar&&WZ.bar.isConnected){WZ.bar.hidden=false;wzBarPaint();return}const b=document.createElement('div');b.id='wzBar';b.setAttribute('role','toolbar');b.setAttribute('aria-label','Warp');
  b.addEventListener('pointerdown',e=>e.stopPropagation());b.addEventListener('click',e=>{const k=e.target.closest('[data-wz]');if(!k)return;e.stopPropagation();wzBarAct(k.dataset.wz,k)});
  arr.after(b);WZ.bar=b;wzBarPaint()}
const WZSN=[['song','Song grid (top bar snap)'],['1','1/4'],['0.5','1/8'],['0.25','1/16'],['0.125','1/32'],['t16','1/16 triplets'],['hits','Only hits on other tracks'],['free','Free (no snap)']];
function wzBarPaint(){const b=WZ.bar,c=WZ.c;if(!b||!c)return;const m=c.warp&&c.warp.mode||'',on=!!(c.warp&&c.warp.on),sn=(WZSN.find(q=>q[0]===(UI.wzSnap||'song'))||WZSN[0])[1].replace(' (top bar snap)','');
  const k=[m,on,sn,UI.wzHits,c.warp&&c.warp.au,c.warp&&c.warp.mp,c.warp&&c.warp.q].join('|');if(k===WZ.bk)return;WZ.bk=k;const ch=(id,t,a)=>'<button type="button" data-wz="'+id+'"'+(a?' class="on"':'')+'>'+t+'</button>';
  b.innerHTML=(wseOn()?ch('wse','Mode: '+(on?(c.warp.mp||m?wseLabel(c):'Auto'):'off')+' ▾',1):ch('m:beats','Beats',on&&m==='beats')+ch('m:','Smooth',on&&m==='')+ch('m:pitch','Re-Pitch',on&&m==='pitch'))+'<i></i>'+ch('snap','Snap: '+sn+' ▾',1)+ch('q','Quantize ▾')+ch('hits','Find hits')+ch('ab',on?'A/B: warped':'A/B: original',!on)+'<i></i>'+ch('apply',WZ.dft.size?'Apply ('+(WZ.dft.size+1)+' clips) ✓':'Apply ✓',1)+ch('x','✕')}
function wzBarAct(id,el){const c=WZ.c;if(!c)return;const cx=WZ.bx||200,cy=WZ.by||200;
  if(id.startsWith('m:')){wrpMode(c,id.slice(2));WZ.bk='';wzBarPaint();return}
  if(id==='wse'){wseMenu(c,cx,cy+34);return}
  if(id==='apply'){wzApply();return}
  if(id==='x'||id==='done'){wzLeave();return}
  if(id==='hits'){wzHpOpen(c);return}
  if(id==='ab'){warpToggle(c);WZ.bk='';wzBarPaint();dirty=true;return}
  if(id==='snap'){openMenu(cx,cy+34,[{head:'Snap while dragging a marker'},...WZSN.map(([v,l])=>({label:l,check:(UI.wzSnap||'song')===v,act:()=>{UI.wzSnap=v==='song'?undefined:v;try{saveUI()}catch(e){}WZ.bk='';wzBarPaint();dirty=true}})),'-',
    {label:'Also snap to hits on other tracks',check:UI.wzHits!==false,keep:true,act:()=>{UI.wzHits=UI.wzHits===false?undefined:false;try{saveUI()}catch(e){}WZ.bk='';wzBarPaint()}},{head:'Hold ⌘ or Alt while dragging: no snap'}]);return}
  if(id==='q'){const it=(n,g,s2)=>({label:n,act:()=>{warpQuantize(c,g,s2);dirty=true}});openMenu(cx,cy+34,[{head:'Quantize: pull the hits onto the grid'},it('1/4',1,1),it('1/8',.5,1),it('1/16',.25,1),it('1/32',.125,1),'-',{head:'Halfway (keeps some feel)'},it('1/8 · 50%',.5,.5),it('1/16 · 50%',.25,.5)]);return}}
function wzBarPlace(){const b=WZ.bar,G=WZ.G;if(!b||!WZ.on)return;wzBarPaint();if(!G){b.hidden=true;return}const z=ZOOM||1,mid=(Math.max(G.x,WZ.xa)+Math.min(G.x+G.w,WZ.xb))/2;
  let top=G.y+G.h+6;const hh=Math.min(arr.height/((window.devicePixelRatio||1)*z),AY+laneH);if(top>hh-36)top=Math.max(AY+4,G.y-40);const left=Math.max(X0+4,Math.min(mid-(b.offsetWidth||520)/2,X0+arrW-(b.offsetWidth||520)-4)),k=Math.round(left)+'|'+Math.round(top);
  if(b.hidden)b.hidden=false;if(k!==WZ.bpk){WZ.bpk=k;b.style.left=(arr.offsetLeft+left)+'px';b.style.top=(arr.offsetTop+top)+'px'}
  const ox=arr.offsetLeft,oy=arr.offsetTop;WZ.bx=(ox+left)*z;WZ.by=(oy+top)*z;const H2=WZ.hp;if(H2&&!H2.hidden){const hk=(ox+left)+'|'+(oy+top+38);if(H2.dataset.k!==hk){H2.dataset.k=hk;H2.style.left=(ox+left)+'px';H2.style.top=(oy+top+38)+'px'}if(H2.querySelector('.n').textContent==='finding hits…')wzHpCount()}}
{const st=document.createElement('style');st.textContent='#wzBar{position:absolute;z-index:30;display:flex;align-items:center;gap:4px;padding:4px 6px;border-radius:16px;background:rgba(26,31,48,.94);border:1px solid rgba(255,255,255,.12);font:500 11.5px Inter,Arial,sans-serif;white-space:nowrap}#wzBar[hidden]{display:none}#wzBar button{all:unset;cursor:pointer;padding:3px 10px;border-radius:11px;color:#cfd6e6;background:rgba(255,255,255,.05);border:1px solid rgba(255,255,255,.08)}#wzBar button:hover{background:rgba(255,255,255,.11)}#wzBar button.on{color:#ffe39a;background:rgba(255,211,90,.2);border-color:rgba(255,211,90,.6);font-weight:700}#wzBar i{width:8px}body.fxmin #wzBar{display:none}#wzHits{position:absolute;z-index:31;display:flex;flex-wrap:wrap;align-items:center;gap:8px;max-width:520px;padding:8px 12px;border-radius:12px;background:rgba(26,31,48,.96);border:1px solid rgba(255,255,255,.12);font:500 11.5px Inter,Arial,sans-serif;color:#cfd6e6}#wzHits[hidden]{display:none}#wzHits input{width:170px;accent-color:#ffd35a}#wzHits .n{min-width:90px;color:#ffe39a}#wzHits button{all:unset;cursor:pointer;padding:3px 10px;border-radius:11px;background:rgba(255,255,255,.06);border:1px solid rgba(255,255,255,.1)}#wzHits button:hover{background:rgba(255,255,255,.12)}#wzHits small{flex-basis:100%;color:#8d97ad}body.fxmin #wzHits{display:none}#wzLine{position:absolute;left:0;top:0;width:1px;z-index:29;pointer-events:none;background:rgba(255,211,90,.55)}#wzLine[hidden]{display:none}';document.head.appendChild(st)}
addEventListener('pointerup',()=>{if(WZ.line&&!WZ.line.hidden){wzLineHide();dirty=true}},true);
window.WZ_HOOKS={enter:wzEnter,leave:wzLeave,state:()=>({on:WZ.on,a:!!WZ.a,c:WZ.c&&WZ.c.id,ba:WZ.ba,bb:WZ.bb,xa:WZ.xa,xb:WZ.xb,pm:WZ.pm,ps:WZ.ps}),snapB:wzSnapB,add:wzAddAt,sel:()=>WZ.sel,hsel:()=>WZ.hsel,hv:()=>WZ.hv,sug:c=>wzSug(c||WZ.c),addHits:wzAddHits,apply:wzApply};
/* ===== end task WZ ===== */
