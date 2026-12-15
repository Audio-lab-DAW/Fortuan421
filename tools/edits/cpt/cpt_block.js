/* ===== task CPT (13 Dec 2026): the Pitch tool on the clip in the arrangement. Ilja picked "Pitch tool in the arrangement" from the clip-editing
   design sheets (picks.md, sheet 5) with one change: it must look like the dark piano roll window, not a yellow clip background ("too much colour
   in the background, too busy"). While the tool is on, the clip's track grows to about 340 px; the clip keeps its name strip and its body turns
   into a dark piano roll (note rows, scale root row lit blue, small keys at the left, the wave only as a faint hint). The sung or played notes of
   the Pitch Editor (task CPE, c.cd.pe) sit on it as blobs in the clip colour: drag one up or down to retune it (Alt = free), click to listen,
   drag on empty space to pick several, double-click splits. A menu floats under the clip: Pitch | Formant | Note gain (what a drag changes),
   Snap to the key, Flatten drift, Vibrato, Split, Join, A/B, Done. Same data and the same render-once stage as the Pitch Editor device, so
   nothing runs while the song plays. Drawn inside lane A's clip drawing (a drawClip wrapper, only for this clip on the arrangement canvas)
   and only when the arrangement is drawn anyway: no loop, timer, canvas or observer of its own.
   Open: the Pitch tool in the left-click tool list, right-click an audio clip > Pitch on the clip, or "On the clip" in the Pitch Editor device.
   Close: Done, Esc. Off: UI.cptX=false.
   v1.494 (task CPT2, Ilja 15 Dec 2026: "build the Pitch tool in the arrangement"): what the first round left out. Drag a note sideways
   to move it in time (the song's Snap, Alt = free), drag its left or right end to make it shorter or longer, and the Pen draws the
   pitch line inside a note by hand (Alt + Pen rubs it out). The render-once stage moves and stretches the audio with the same
   pitch-synchronous shifter. While a note or a pen line is dragged only the clip's box is drawn again (like the Warp tool's drag
   frame; UI.cptFast=false draws everything). ===== */
const CPT={on:false,c:null,t:null,v:null,G:null,bar:null,bk:'',bpk:'',mode:'p',dr:null,box:null,cs:''};
const CPTH=340,CPTK=44,CPTY='rgba(255,211,90,';
function cptOk(){return typeof UI!=='object'||(UI.cptX!==false&&cpeOn())}
function cptTi(c){for(let i=0;i<S.tracks.length;i++)if(S.tracks[i].clips.includes(c))return i;return -1}
function cptDirty(){try{if(!cptFastOn())UVT.force=1}catch(e){}dirty=true}
function cptFastOn(){return UI.cptFast!==false&&!!(CPT.dr&&CPT.dr.mv||CPT.box)}
function cptPe(c){return c&&c.cd&&c.cd.pe||null}
function cptA(c){const B=cdvBase(c);if(!B)return null;return CPE.an.get(cpeReg(c,B).k)||null}
/* seconds of the clip's audio <-> arrangement x (the same linear map the Pitch Editor device uses) */
function cptMap(c,G,B){const dur=B.buf.length/B.buf.sampleRate,k=B.full>0?B.full/dur:(S.bpm||120)/60;return{k,x:t=>G.x+(t*k-c.off)*V.ppb,t:x=>((x-G.x)/V.ppb+c.off)/k}}
function cptView(c,pe){if(CPT.v)return CPT.v;const sh=cpeShift(c);let lo=1e9,hi=-1e9;for(const n of pe&&pe.n||[]){const m=n.p+(+n.d||0)+sh;lo=Math.min(lo,m);hi=Math.max(hi,m)}
  if(lo>hi){lo=55;hi=69}const span=Math.max(16,Math.ceil(hi-lo)+6),mid=Math.round((lo+hi)/2);CPT.v={p0:mid-span/2,p1:mid+span/2};return CPT.v}
/* ---------- open / close ---------- */
function cptEnter(c){if(!c||c.notes||!c.buf||!cptOk())return false;try{if(typeof WZ==='object'&&WZ.on)wzLeave()}catch(e){}
  if(CPT.on&&CPT.c===c)return true;const i=cptTi(c);if(i<0)return false;
  CPT.on=true;CPT.c=c;CPT.t=S.tracks[i];CPT.v=null;CPT.dr=null;CPT.box=null;CPT.bk='';CPT.bpk='';if(CPE.cid!==c.id){CPE.cid=c.id;CPE.sel.clear()}selC=c.id;
  try{layoutRows();renderHeaders();if(typeof laneH==='number'&&laneH>0){const top=TRY[i]-V.y,h=lgzTh(i);if(top+h>laneH-8)V.y+=top+h-laneH+8;if(TRY[i]-V.y<0)V.y=TRY[i]}clampV();cptHdr()}catch(e){}
  const pe=cptPe(c),B=cdvBase(c);if(!pe||!pe.f){cpeFind(c,false).then(()=>{CPT.v=null;cptDirty();cptBarPaint()})}else if(B)cpeAnalyse(c,B).then(()=>cptDirty()).catch(()=>{});
  document.body.classList.add('cptOn');cptBarMake();cptDirty();try{lgtPaint()}catch(e){}return true}
function cptLeave(){if(!CPT.on)return;CPT.on=false;CPT.c=null;CPT.t=null;CPT.dr=null;CPT.box=null;CPT.G=null;if(CPT.bar)CPT.bar.hidden=true;document.body.classList.remove('cptOn');
  try{layoutRows();renderHeaders();cptHdr()}catch(e){}cptDirty()}
/* the clip's track grows while the tool is on */
{const _lz=lgzTh;lgzTh=function(x){const b=_lz.apply(this,arguments);if(!CPT.on||!CPT.t)return b;const t=typeof x==='number'?S.tracks[x]:x;if(t!==CPT.t)return b;
  return Math.max(b,Math.round(Math.min(CPTH,Math.max(V.th,(typeof laneH==='number'&&laneH>0?laneH:700)*.8))))}}
/* the track's header grows with it (lane A's lgzHdr sizes only the auto-zoomed track) */
{const _lh=lgzHdr;lgzHdr=function(){const r=_lh.apply(this,arguments);try{cptHdr()}catch(e){}return r}}
function cptHdr(){const t=CPT.on&&CPT.t,i=t?S.tracks.indexOf(t):-1,h=i>=0?lgzTh(i):0,k=t&&h>V.th?t.id+'@'+h:'';let el=cptHdr.el;
  if(k===cptHdr.k&&(!el||el.isConnected))return;cptHdr.k=k;if(el&&el.isConnected&&!(lgzHdr.el===el)){el.style.removeProperty('--th');el.style.removeProperty('--mh');el.classList.remove('lgzbig')}cptHdr.el=null;
  if(!k||typeof hdrin==='undefined'||!hdrin)return;el=[...hdrin.children].find(e=>e.classList.contains('hdr')&&e.dataset&&e.dataset.id===String(t.id));
  if(el){el.style.setProperty('--th',h+'px');el.style.setProperty('--mh',Math.max(4,h-7)+'px');el.classList.add('lgzbig');cptHdr.el=el}}
/* this clip is drawn straight onto the arrangement (not from the per-clip picture cache), so edits show at once */
{const _cc=drawClipC;drawClipC=function(g,t,c,G,w){if(CPT.on&&CPT.c&&c&&c.id===CPT.c.id){drawClip(g,t,c,G,w);return}return _cc.apply(this,arguments)}}
{const _dc=drawClip;drawClip=function(g,t,c,G,w){const r=_dc.apply(this,arguments);if(CPT.on&&CPT.c&&c&&c.id===CPT.c.id&&g.canvas===arr&&G.bh>=40)try{cptDraw(g,t,c,G)}catch(e){console.error('task CPT',e)}return r}}
/* ---------- drawing: the dark piano roll body, keys, wave hint, blobs ---------- */
function cptDraw(g,t,c,G){const pe=cptPe(c),B=cdvBase(c),col=t.color||'#8ab4e8',top=G.by,bot=G.y+G.h,bh=bot-top,vx0=Math.max(G.x,X0),vx1=Math.min(G.x+G.w,X0+arrW);if(vx1-vx0<4)return;
  CPT.G={x:G.x,y:G.y,w:G.w,h:G.h,by:G.by};const V2=cptView(c,pe),rh=bh/(V2.p1-V2.p0),ys=m=>bot-(m-V2.p0)*rh,K=cpeKey(pe),sh=cpeShift(c);
  g.save();g.beginPath();g.rect(vx0,top,vx1-vx0,bh);g.clip();g.fillStyle='#0d0f15';g.fillRect(vx0,top,vx1-vx0,bh);
  for(let m=Math.floor(V2.p0);m<=Math.ceil(V2.p1);m++){const y=ys(m+.5),pc=((m%12)+12)%12,blk=[1,3,6,8,10].includes(pc);g.fillStyle=blk?'#0b0c12':'#12141b';g.fillRect(vx0,y,vx1-vx0,Math.max(1,rh-1));
    if(pc===K.r){g.fillStyle='rgba(99,204,255,.10)';g.fillRect(vx0,y,vx1-vx0,Math.max(1,rh-1))}}
  {const b0=Math.max(c.start,V.x+(vx0-X0)/V.ppb),b1=Math.min(c.start+c.len,V.x+(vx1-X0)/V.ppb),step=V.ppb<6?4:1;for(let b=Math.ceil(b0/step)*step;b<=b1;b+=step){const x=Math.round(G.x+(b-c.start)*V.ppb),bp=barPos(b),bar=Math.abs(bp.start-b)<1e-6;
    g.fillStyle=bar?'rgba(255,255,255,.10)':'rgba(255,255,255,.035)';g.fillRect(x,top,1,bh)}}
  if(B){const M=cptMap(c,G,B),P=B.peaks;if(P&&P.length){const N=P.length/2,dur=B.buf.length/B.buf.sampleRate,mid=top+bh/2;g.fillStyle=col;g.globalAlpha=.07;
      const tm=cptWarpT(pe,dur),st=x=>tm?tm(M.t(x)):M.t(x);for(let x=Math.floor(vx0);x<vx1;x+=2){const a=Math.floor(st(x)/dur*N),z=Math.max(a+1,Math.floor(st(x+2)/dur*N));let mx=0;for(let q=Math.max(0,a);q<Math.min(N,z);q++)mx=Math.max(mx,P[2*q+1],-P[2*q]);if(mx>0)g.fillRect(x,mid-mx*bh*.45,2,Math.max(1,mx*bh*.9))}g.globalAlpha=1}
    const A=cptA(c);if(!pe||!pe.f||!A){g.font='600 12px Inter, Arial, sans-serif';g.fillStyle='rgba(255,255,255,.6)';g.fillText(CPE.busy===c.id||!pe||!pe.f?'Finding the notes…':'Reading the pitch…',vx0+CPTK+10,top+20)}
    else cptBlobs(g,c,pe,A,M,ys,rh,col,sh,vx0,vx1)}
  if(CPT.box&&CPT.box.c===c){const q=CPT.box,x0=Math.min(q.x0,q.x1),y0=Math.min(q.y0,q.y1);g.fillStyle='rgba(255,255,255,.08)';g.fillRect(x0,y0,Math.abs(q.x1-q.x0),Math.abs(q.y1-q.y0));g.strokeStyle='rgba(255,255,255,.75)';g.setLineDash([4,3]);g.lineWidth=1;g.strokeRect(x0+.5,y0+.5,Math.abs(q.x1-q.x0),Math.abs(q.y1-q.y0));g.setLineDash([])}
  if(vx1-vx0>CPTK+20){const kx=vx0;g.fillStyle='rgba(13,15,21,.86)';g.fillRect(kx,top,CPTK,bh);g.font='9.5px Inter, Arial, sans-serif';
    for(let m=Math.floor(V2.p0);m<=Math.ceil(V2.p1);m++){const y=ys(m+.5),pc=((m%12)+12)%12,blk=[1,3,6,8,10].includes(pc),hh=Math.max(1,rh-1);g.fillStyle=blk?'#15171d':'#e9ebf0';g.fillRect(kx+2,y,blk?9:14,hh);
      if(rh>=9){g.fillStyle=pc===K.r?col:'rgba(255,255,255,.5)';g.fillText(nname(m),kx+18,y+hh/2+3.5)}}}
  g.restore();g.strokeStyle=col;g.globalAlpha=.55;g.lineWidth=1;g.strokeRect(Math.round(vx0)+.5,Math.round(top)+.5,Math.round(vx1-vx0)-1,Math.round(bh)-1);g.globalAlpha=1}
/* the wave hint follows notes moved in time: output seconds -> source seconds (null when nothing moved) */
function cptWarpT(pe,dur){const o=pe&&pe.n?cpeTm(pe.n,1,dur):null;if(!o)return null;return t=>{let j=0;while(j+2<o.length&&t>=o[j+1][1])j++;const a=o[j],b=o[j+1],d=b[1]-a[1];return a[0]+(d>0?(t-a[1])*(b[0]-a[0])/d:0)}}
/* one blob: loudness = thickness, rounded ends; returns the outline path on g */
function cptShape(g,A,n,M,y,rh,fa,fb,org){const X=org?(t=>M.x(t)):(t=>M.x(cpeTX(n,t))),x0=X(n.s),x1=X(n.e),w=Math.max(2,x1-x0),r=Math.min(rh*.55,w/2),top=[],bot=[];const st=Math.max(1,Math.floor((fb-fa)/Math.max(4,w/3)));
  for(let f=fa;f<=fb;f+=st){const x=X(cpeT(A,f));const a=clamp((A.rms[f]-(A.rmax-40))/40,0,1),e=Math.min(1,Math.min(x-x0,x1-x)/r);const hh=Math.max(2,(.35+.65*a)*rh*.95*Math.sqrt(Math.max(0,e)));top.push([x,y-hh]);bot.push([x,y+hh])}
  g.beginPath();if(top.length<2){rr(g,x0,y-rh*.45,w,rh*.9,Math.min(rh*.45,w/2));return}g.moveTo(x0,y);for(const p of top)g.lineTo(p[0],p[1]);g.lineTo(x1,y);for(let i=bot.length-1;i>=0;i--)g.lineTo(bot[i][0],bot[i][1]);g.closePath()}
function cptBlobs(g,c,pe,A,M,ys,rh,col,sh,vx0,vx1){const R=Math.max(1,Math.round(.075*A.sr/A.hop)),fr=t=>(t*A.sr-A.o0)/A.hop,cvs=new Float32Array(A.F),ab=pe.on===false;for(let q=0;q<A.F;q++)cvs[q]=A.cv[q]+sh;let tag=null;
  for(const n of pe.n){const x0=M.x(Math.min(n.s,cpeTX(n,n.s))),x1=M.x(Math.max(n.e,cpeTX(n,n.e)));if(x1<vx0||x0>vx1)continue;const tm=!!(n.t||(n.k&&n.k!==1));const fa=Math.max(0,Math.ceil(fr(n.s))),fb=Math.min(A.F-1,Math.floor(fr(n.e)));if(fb<fa)continue;
    const d=+n.d||0,y=ys(n.p+d+sh),on=CPE.sel.has(n);
    if(Math.abs(d)>=.01||tm){cptShape(g,A,n,M,ys(n.p+sh),rh,fa,fb,true);g.strokeStyle='rgba(255,255,255,.6)';g.setLineDash([2,3]);g.lineWidth=1;g.stroke();g.setLineDash([])}
    cptShape(g,A,n,M,y,rh,fa,fb);g.globalAlpha=ab?.4:1;g.fillStyle=on?'#fff3cf':col;g.fill();g.globalAlpha=1;if(on){g.strokeStyle='#fff';g.lineWidth=2;g.stroke()}
    if(fb>fa){const tg=new Float32Array(fb-fa+1);cpeWOff(cvs,fa,fb,R,{p:n.p+sh,d:n.d,dr:n.dr,vb:n.vb,pl:n.pl},tg);g.save();g.clip();g.strokeStyle='rgba(10,12,19,.75)';g.lineWidth=1.3;g.beginPath();let pen=false;
      for(let q=fa;q<=fb;q++){const v=cvs[q],o=tg[q-fa];if(!(v===v&&o===o)){pen=false;continue}const xx=M.x(ab?cpeT(A,q):cpeTX(n,cpeT(A,q))),yy=ab?ys(v):ys(v+o);pen?g.lineTo(xx,yy):g.moveTo(xx,yy);pen=true}g.stroke();g.restore()}
    if(on&&(Math.abs(d)>=.01||(CPT.dr&&CPT.dr.n===n)))tag={n,x:M.x(cpeTX(n,n.s)),y:y-rh*1.05-4}}
  if(tag){const n=tag.n,m=n.p+(+n.d||0)+sh,o=n.p+sh,ct=v=>{const k=Math.round((v-Math.round(v))*100);return k?(k>0?' +':' −')+Math.abs(k)+' ct':''};
    let s=nname(Math.round(m))+ct(m)+' · was '+nname(Math.round(o))+ct(o);const dk=CPT.dr&&CPT.dr.n===n&&CPT.dr.k;if(dk==='t'){const ms=Math.round((+n.t||0)*1000);s=(ms>0?'+':ms<0?'−':'')+Math.abs(ms)+' ms'+' · '+nname(Math.round(m))}else if(dk==='k')s='Length ×'+(n.k||1).toFixed(2)+' · '+Math.round((n.e-n.s)*(n.k||1)*1000)+' ms';else if(dk==='pen')s='Pen · '+nname(Math.round(m))+(CPT.dr.alt?' · rubbing out':'');else if(CPT.mode==='fm')s='Formant '+((+n.fm||0)>0?'+':'')+(+n.fm||0).toFixed(1)+' st';else if(CPT.mode==='g')s='Gain '+((+n.g||0)>0?'+':'')+(+n.g||0).toFixed(1)+' dB';
    g.font='600 11px Inter, Arial, sans-serif';const tw=g.measureText(s).width+14,tx=Math.max(vx0+CPTK+2,Math.min(tag.x,vx1-tw-2)),ty=Math.max(CPT.G.by+2,tag.y-16);g.fillStyle='rgba(8,10,18,.88)';rr(g,tx,ty,tw,18,9);g.fill();g.fillStyle='#fff';g.fillText(s,tx+7,ty+12.5)}}
/* ---------- editing on the clip ---------- */
function cptGeo(){const c=CPT.c;if(!c)return null;const i=cptTi(c);if(i<0)return null;return clipGeom(i,c)}
function cptHit(x,y){const c=CPT.c,G=cptGeo(),pe=cptPe(c),B=cdvBase(c);if(!G||!pe||!B)return null;const top=G.by,bot=G.y+G.h;if(x<Math.max(G.x,X0)||x>Math.min(G.x+G.w,X0+arrW)||y<top||y>bot)return null;
  const M=cptMap(c,G,B),V2=cptView(c,pe),rh=(bot-top)/(V2.p1-V2.p0),t=M.t(x),sh=cpeShift(c);let best=null,bd=1e9;
  const pen=CPT.mode==='pen';for(const n of pe.n){if(t<cpeTX(n,n.s)||t>cpeTX(n,n.e))continue;const yy=bot-(n.p+(+n.d||0)+sh-V2.p0)*rh,d=Math.abs(yy-y);if((pen||d<Math.max(rh*.9,7))&&d<bd){bd=d;best=n}}
  let edge=null;if(best&&!pen){const xa=M.x(cpeTX(best,best.s)),xb=M.x(cpeTX(best,best.e));if(xb-xa>=14){if(x-xa<5)edge='l';else if(xb-x<5)edge='r'}}
  return{G,M,pe,rh,t,ts:best?cpeTI(best,t):t,n:best,edge,key:x<Math.max(G.x,X0)+CPTK,top,bot,V2}}
function cptSplit(c,pe,n,t){return !!cpeSplitAt(cptA(c),pe,n,t)}
function cptJoin(c,pe){const L=pe.n.filter(n=>CPE.sel.has(n)).sort((x,y)=>x.s-y.s);if(L.length<2){toast('Pick two or more notes that follow each other (Shift-click), then Join.');return false}const A=cptA(c);let k=0;
  let tk=0;for(let i=L.length-1;i>0;i--){const p=L[i-1],q=L[i];if(q.s-p.e>.15)continue;if(Math.abs((+p.t||0)-(+q.t||0))>.001||Math.abs((p.k||1)-(q.k||1))>.001){tk++;continue}const tg=p.p+(+p.d||0);p.e=q.e;delete p.pl;const m=A?cpeMed(A,p.s,p.e):NaN;if(m===m)p.p=+m.toFixed(3);if(p.d)p.d=+(tg-p.p).toFixed(3);pe.n.splice(pe.n.indexOf(q),1);CPE.sel.delete(q);k++}
  if(!k)toast(tk?'Those notes were moved in time differently: reset their timing first (Snap ▾ > Reset timing).':'Those notes are too far apart to join.');return k>0}
function cptDone(){changed(false);cptDirty();cptBarPaint();try{if(CDV.shown)renderFx()}catch(e){}}
addEventListener('pointerdown',e=>{if(!CPT.on||e.target!==arr||e.button!==0)return;const{x,y}=arrPt(e),H=cptHit(x,y);if(!H)return;e.preventDefault();e.stopImmediatePropagation();
  const c=CPT.c,pe=H.pe;if(H.key)return;const n=H.n;
  if(n){if(e.shiftKey||e.metaKey||e.ctrlKey){CPE.sel.has(n)?CPE.sel.delete(n):CPE.sel.add(n)}else if(!CPE.sel.has(n)){CPE.sel.clear();CPE.sel.add(n)}
    if(CPT.mode==='pen'){cptPen(e,H,c,pe,n);return}
    const L=pe.n.filter(q=>CPE.sel.has(q)),k=CPT.mode==='fm'?'fm':CPT.mode==='g'?'g':'d',o=L.map(q=>+q[k]||0),eg=k==='d'&&H.edge&&L.length===1?H.edge:null;let mv=false,ax=null;try{arr.setPointerCapture(e.pointerId)}catch(_){}CPT.dr={n,mv:false};cptDirty();
    const ot=L.map(q=>({t:+q.t||0,k:q.k||1})),lim=k==='d'?cptLim(c,pe,L):null;
    const Mv=ev=>{const p=arrPt(ev),dy=p.y-y,dx=p.x-x;if(!mv&&Math.abs(dy)<3&&Math.abs(dx)<3)return;if(!mv){mv=true;pushUndo();CPT.dr.mv=true;ax=eg?'k':k==='d'&&Math.abs(dx)>Math.abs(dy)*1.2?'t':'y';CPT.dr.k=ax==='y'?'p':ax}
      if(ax==='t'||ax==='k'){cptTime(c,n,L,ot,lim,ax,eg,dx/V.ppb/H.M.k,ev.altKey);cptDirty();return}
      L.forEach((q,i)=>{if(k==='d'){let d=o[i]-dy/H.rh;if(!ev.altKey)d=Math.round(q.p+d)-q.p;q.d=Math.abs(d)<.005?0:+d.toFixed(3)}else if(k==='fm'){const v=clamp(o[i]-dy*.08,-12,12);q.fm=Math.abs(v)<.05?0:+v.toFixed(1)}else{const v=clamp(o[i]-dy*.2,-24,12);q.g=Math.abs(v)<.05?0:+v.toFixed(1)}});cptDirty()};
    const Up=()=>{removeEventListener('pointermove',Mv,true);removeEventListener('pointerup',Up,true);CPT.dr=null;if(mv)cptDone();else{cpeAud(c,{s:cpeTX(n,n.s),e:cpeTX(n,n.e)});cptDirty();cptBarPaint()}};
    addEventListener('pointermove',Mv,true);addEventListener('pointerup',Up,true);return}
  if(!(e.shiftKey||e.metaKey||e.ctrlKey))CPE.sel.clear();CPT.box={c,x0:x,y0:y,x1:x,y1:y};cptDirty();
  const Mv=ev=>{const p=arrPt(ev);CPT.box.x1=clamp(p.x,Math.max(H.G.x,X0),H.G.x+H.G.w);CPT.box.y1=clamp(p.y,H.top,H.bot);cptDirty()};
  const Up=()=>{removeEventListener('pointermove',Mv,true);removeEventListener('pointerup',Up,true);const q=CPT.box;CPT.box=null;if(!q)return;const sh=cpeShift(c);
    if(Math.abs(q.x1-q.x0)>3||Math.abs(q.y1-q.y0)>3){const ta=H.M.t(Math.min(q.x0,q.x1)),tb=H.M.t(Math.max(q.x0,q.x1)),pa=H.V2.p0+(H.bot-Math.max(q.y0,q.y1))/H.rh,pb=H.V2.p0+(H.bot-Math.min(q.y0,q.y1))/H.rh;
      for(const n2 of pe.n){const m=n2.p+(+n2.d||0)+sh;if(n2.e>ta&&n2.s<tb&&m>pa-.5&&m<pb+.5)CPE.sel.add(n2)}}cptDirty();cptBarPaint();try{if(CDV.shown)renderFx()}catch(e){}};
  addEventListener('pointermove',Mv,true);addEventListener('pointerup',Up,true)},true);
addEventListener('dblclick',e=>{if(!CPT.on||e.target!==arr)return;const{x,y}=arrPt(e),H=cptHit(x,y);if(!H)return;e.preventDefault();e.stopImmediatePropagation();if(!H.n||CPT.mode==='pen')return;
  pushUndo();if(cptSplit(CPT.c,H.pe,H.n,H.ts))cptDone();else UNDO.pop()},true);
/* ---------- timing: move (sideways drag) and stretch (drag an end) ---------- */
/* how far the picked notes may move: never over an unpicked neighbour (5 ms gap), never out of the audio */
function cptLim(c,pe,L){const B=cdvBase(c),dur=B?B.buf.length/B.buf.sampleRate:1e9,S2=[...pe.n].sort((a,b)=>a.s-b.s),gap=.005;let lo=-1e9,hi=1e9;
  for(const q of L){const i=S2.indexOf(q);let pv=null,nx=null;for(let j=i-1;j>=0;j--){if(!CPE.sel.has(S2[j])){pv=S2[j];break}}for(let j=i+1;j<S2.length;j++){if(!CPE.sel.has(S2[j])){nx=S2[j];break}}
    const a=cpeTX(q,q.s),b=cpeTX(q,q.e);lo=Math.max(lo,(pv?cpeTX(pv,pv.e):0)+gap-a);hi=Math.min(hi,(nx?cpeTX(nx,nx.s):dur)-gap-b)}
  return{lo:Math.min(0,lo),hi:Math.max(0,hi)}}
/* dt = seconds of the clip's audio the pointer moved; snaps the note's start (or the dragged end) to the song's Snap unless Alt */
function cptTime(c,n,L,ot,lim,ax,eg,dt,alt){const B=cdvBase(c);if(!B)return;const kk=B.full>0?B.full/(B.buf.length/B.buf.sampleRate):(S.bpm||120)/60,og=c.start-c.off,
    sn=v=>alt?v:(snapA(og+v*kk,false)-og)/kk,i0=L.indexOf(n),o0=ot[i0],len=n.e-n.s,a0=n.s+o0.t,b0=a0+len*o0.k;
  if(ax==='t'){let d=sn(a0+dt)-a0;d=clamp(d,lim.lo,lim.hi);L.forEach((q,i)=>{const v=ot[i].t+d;if(Math.abs(v)<1e-4)delete q.t;else q.t=+v.toFixed(4)});return}
  if(eg==='r'){const b=clamp(sn(b0+dt),a0+.03,b0+lim.hi);const k2=clamp((b-a0)/len,.25,4);if(Math.abs(k2-1)<1e-3)delete n.k;else n.k=+k2.toFixed(4);return}
  const a=clamp(sn(a0+dt),a0+lim.lo,b0-.03),k2=clamp((b0-a)/len,.25,4),a2=b0-len*k2;if(Math.abs(k2-1)<1e-3)delete n.k;else n.k=+k2.toFixed(4);const t2=a2-n.s;if(Math.abs(t2)<1e-4)delete n.t;else n.t=+t2.toFixed(4)}
/* ---------- the Pen: draw the pitch line inside notes (Alt rubs it out) ---------- */
function cptPenAt(c,pe,H,x,y,alt){const t=H.M.t(x),sh=cpeShift(c),m=H.V2.p0+(H.bot-y)/H.rh;for(const n of pe.n){const a=cpeTX(n,n.s),b=cpeTX(n,n.e);if(t<a||t>b)continue;
  const N=clamp(Math.round((n.e-n.s)/.02),8,128);if(!n.pl||n.pl.length!==N+1){const o=n.pl;n.pl=new Array(N+1).fill(null);if(o&&o.length>1)for(let i=0;i<=N;i++){const u=i/N*(o.length-1),j=Math.round(u);n.pl[i]=o[j]}}
  const i=Math.round((cpeTI(n,t)-n.s)/(n.e-n.s)*N);if(i<0||i>N)continue;n.pl[i]=alt?null:+(m-(n.p+(+n.d||0)+sh)).toFixed(2);if(!cpeHasPl(n))delete n.pl}}
function cptPen(e,H,c,pe,n){pushUndo();try{arr.setPointerCapture(e.pointerId)}catch(_){}const p0=arrPt(e);let lx=p0.x,ly=p0.y;CPT.dr={n,mv:true,k:'pen',alt:e.altKey};cptPenAt(c,pe,H,lx,ly,e.altKey);cptDirty();
  const Mv=ev=>{const p=arrPt(ev),st=Math.max(1,Math.ceil(Math.abs(p.x-lx)/2));for(let s2=1;s2<=st;s2++)cptPenAt(c,pe,H,lx+(p.x-lx)*s2/st,ly+(p.y-ly)*s2/st,ev.altKey);lx=p.x;ly=p.y;CPT.dr.alt=ev.altKey;cptDirty()};
  const Up=()=>{removeEventListener('pointermove',Mv,true);removeEventListener('pointerup',Up,true);CPT.dr=null;cptDone()};addEventListener('pointermove',Mv,true);addEventListener('pointerup',Up,true)}
/* the pointer shows what a press will do: ends stretch, the pen draws */
addEventListener('pointermove',e=>{if(!CPT.on||e.target!==arr||CPT.dr||CPT.box||e.buttons)return;const{x,y}=arrPt(e),H=cptHit(x,y);if(!H||H.key)return;
  const cu=CPT.mode==='pen'?'crosshair':H.edge?'ew-resize':H.n?(CPT.mode==='p'?'move':'ns-resize'):'';if(arr.style.cursor!==cu)arr.style.cursor=cu});
addEventListener('wheel',e=>{if(!CPT.on||e.target!==arr||e.ctrlKey||e.metaKey||e.altKey||e.shiftKey||Math.abs(e.deltaX)>Math.abs(e.deltaY))return;const{x,y}=arrPt(e),H=cptHit(x,y);if(!H)return;
  e.preventDefault();e.stopImmediatePropagation();const s=Math.sign(e.deltaY)*Math.max(1,Math.round(Math.abs(e.deltaY)/60));CPT.v.p0-=s;CPT.v.p1-=s;cptDirty()},{capture:true,passive:false});
addEventListener('keydown',e=>{if(!CPT.on||e.key!=='Escape'||document.querySelector('.ctxm'))return;const tg=e.target;if(tg&&(tg.tagName==='INPUT'||tg.tagName==='TEXTAREA'||tg.tagName==='SELECT'))return;
  e.preventDefault();e.stopImmediatePropagation();if(CPE.sel.size){CPE.sel.clear();cptDirty();cptBarPaint();return}cptLeave()},true);
/* the arrangement draws: keep the clip (undo swaps clip objects), then place the menu */
{const _d=drawArr;drawArr=function(ph){if(CPT.on&&CPT.c&&!ph){const f=findClip(CPT.c.id);if(!f||f.c.notes)cptLeave();else if(f.c!==CPT.c){CPT.c=f.c;CPT.t=f.t;CPE.sel.clear();CPT.bk=''}}
  if(CPT.on&&!ph&&CPT.G&&cptFastOn()){/* v1.494: while dragging, only the clip's box is drawn again (the Warp tool's drag frame pattern) */const G=CPT.G,g=arr.getContext('2d'),d=(window.devicePixelRatio||1)*ZOOM,on=UVT.on;
    g.save();g.setTransform(d,0,0,d,0,0);g.beginPath();g.rect(G.x-2,Math.max(G.y-2,AY),G.w+4,G.h+4);g.clip();PACR=[[G.x-PACM,G.y-PACM,G.x+G.w+PACM,G.y+G.h+PACM]];UVT.on=false;
    let r;try{r=_d.apply(this,arguments)}finally{UVT.on=on;PACR=null;g.restore()}UVT.base=null;return r}
  const r=_d.apply(this,arguments);if(CPT.on&&!ph)try{cptBarPlace()}catch(e){console.error('task CPT',e)}return r}}
/* ---------- the menu under the clip ---------- */
function cptBarMake(){if(CPT.bar&&CPT.bar.isConnected){CPT.bar.hidden=false;CPT.bk='';cptBarPaint();return}const b=document.createElement('div');b.id='cptBar';b.setAttribute('role','toolbar');b.setAttribute('aria-label','Pitch tool');
  b.addEventListener('pointerdown',e=>e.stopPropagation());b.addEventListener('click',e=>{const k=e.target.closest('[data-cpt]');if(!k)return;e.stopPropagation();cptAct(k.dataset.cpt,e)});arr.after(b);CPT.bar=b;cptBarPaint()}
function cptSelL(pe){return cpeSelN(pe)}
function cptBarPaint(){const b=CPT.bar,c=CPT.c;if(!b||!c)return;const pe=cptPe(c),K=cpeKey(pe),busy=CPE.busy===c.id||!pe||!pe.f,L=pe&&pe.n?cptSelL(pe):[],n0=L[0]||{},vb=Math.round((n0.vb==null?1:+n0.vb)*100),fl=L.length>0&&L.every(n=>(+n.dr||0)>0),ab=pe&&pe.on===false;
  const k=[CPT.mode,K.r,K.s,busy,vb,fl,ab,L.length,CPE.sel.size].join('|');if(k===CPT.bk)return;CPT.bk=k;const it=(id,t,cl,ti)=>'<button type="button" data-cpt="'+id+'"'+(cl?' class="'+cl+'"':'')+(ti?' title="'+ti+'"':'')+'>'+t+'</button>';
  b.innerHTML=(busy?'<span class="cptw">Finding the notes…</span>':
    it('m:p','Pitch',CPT.mode==='p'?'on':'','Drag a note up or down to retune it, sideways to move it in time, its ends to make it shorter or longer (Alt = free)')+it('snap','Snap: '+CPENM[K.r]+' '+(K.s==='chromatic'?'chromatic':K.s)+' ▾','','Pull notes onto the key (the piano roll\'s key unless you pick one)')+it('flat','Flatten drift',fl?'on':'','Takes the slow wandering out of the pitch inside each note (vibrato stays)')+it('vib','Vibrato '+vb+'% ▾')
    +it('m:pen','Pen',CPT.mode==='pen'?'on':'','Draw the pitch line inside a note by hand (Alt + drag rubs it out)')+it('m:fm','Formant',CPT.mode==='fm'?'on':'','Drag a note up or down to change its voice colour (formant), pitch stays')+it('m:g','Note gain',CPT.mode==='g'?'on':'','Drag a note up or down to change its loudness')+'<i></i>'
    +it('split','Split','','Splits the picked note at the playhead (or in the middle); double-click a note does the same where you click')+it('join','Join','','Joins the picked notes that follow each other')+'<i></i>'
    +it('ab',ab?'A/B: original':'A/B',ab?'on':'','Hear the clip without the pitch edits'))+it('done','Done ✓','done')}
function cptAct(id,e){const c=CPT.c;if(!c)return;const pe=cptPe(c);if(id==='done'){cptLeave();return}if(!pe||!pe.f)return;const L=cptSelL(pe),amt=UI.cpeAmt??1;
  if(id.startsWith('m:')){CPT.mode=id.slice(2);cptBarPaint();cptDirty();return}
  if(id==='flat'){const on=L.length>0&&L.every(n=>(+n.dr||0)>0);pushUndo();cpeApply(pe,{dr:on?0:amt},L);cptDone();return}
  if(id==='ab'){pushUndo();pe.on=pe.on===false?true:false;if(pe.on)delete pe.on;cptDone();return}
  if(id==='split'){const S2=pe.n.filter(n=>CPE.sel.has(n));if(!S2.length){toast('Pick a note first (click it), then Split. Or double-click a note where it should be cut.');return}
    const B=cdvBase(c),k=B&&B.full>0?B.full/(B.buf.length/B.buf.sampleRate):(S.bpm||120)/60,tp=(pos-c.start+c.off)/k;pushUndo();let ok=false;for(const n of S2){const u=cpeTI(n,tp),t=u>n.s+.03&&u<n.e-.03?u:(n.s+n.e)/2;ok=cptSplit(c,pe,n,t)||ok}if(ok)cptDone();else UNDO.pop();return}
  if(id==='join'){pushUndo();if(cptJoin(c,pe))cptDone();else UNDO.pop();return}
  const cx=e.clientX,cy=e.clientY+16;
  if(id==='vib'){openMenu(cx,cy,[{head:CPE.sel.size?'Vibrato of the picked notes':'Vibrato of every note'},...[0,25,50,100,150,200].map(v=>({label:v+'%'+(v===100?' (as sung)':v===0?' (none)':''),act:()=>{pushUndo();for(const n of L){n.vb=v/100;if(n.vb===1)delete n.vb}cptDone()}}))]);return}
  if(id==='snap'){const K=cpeKey(pe),scs=['chromatic',...Object.keys(SCALES).filter(s=>s!=='none')];
    openMenu(cx,cy,[{label:CPE.sel.size?'Snap the picked notes now':'Snap every note now',act:()=>{pushUndo();cpeApply(pe,{snap:amt},L);cptDone()}},{label:'Reset pitch'+(CPE.sel.size?' of the picked notes':''),act:()=>{pushUndo();cpeApply(pe,{d:0},L);cptDone()}},
      {label:'Reset timing'+(CPE.sel.size?' of the picked notes':''),act:()=>{pushUndo();cpeApply(pe,{t:0,k:1},L);cptDone()}},
      {label:'Clear drawn pitch'+(CPE.sel.size?' of the picked notes':''),act:()=>{pushUndo();for(const n of L)delete n.pl;cptDone()}},'-',
      {label:'Key: '+CPENM[K.r],kids:CPENM.map((m,i)=>({label:m,check:i===K.r,act:()=>{pe.key=i;if(!pe.sc)pe.sc=K.s;cptDone()}}))},
      {label:'Scale: '+K.s,kids:scs.map(s=>({label:s,check:s===K.s,act:()=>{pe.sc=s;if(pe.key==null)pe.key=K.r;cptDone()}}))},
      ...(pe.key!=null||pe.sc?[{label:'Follow the piano roll\'s key',act:()=>{delete pe.key;delete pe.sc;cptDone()}}]:[])]);return}}
function cptBarPlace(){const b=CPT.bar,G=CPT.G;if(!b||!CPT.on)return;cptBarPaint();if(!G){b.hidden=true;return}const z=ZOOM||1,vx0=Math.max(G.x,X0),vx1=Math.min(G.x+G.w,X0+arrW),mid=(vx0+vx1)/2,bw=b.offsetWidth||640;
  let top=G.y+G.h+6;const hh=Math.min(arr.height/((window.devicePixelRatio||1)*z),AY+laneH);if(top>hh-38)top=Math.max(AY+4,G.by+4);const left=clamp(mid-bw/2,X0+4,Math.max(X0+4,X0+arrW-bw-4)),k=Math.round(left)+'|'+Math.round(top);
  if(b.hidden)b.hidden=false;if(k!==CPT.bpk){CPT.bpk=k;b.style.left=(arr.offsetLeft+left)+'px';b.style.top=(arr.offsetTop+top)+'px'}}
/* ---------- ways in: the tool list, the clip menu, the Pitch Editor device ---------- */
try{if(UI.cptX!==false&&!LGT.tools.some(o=>o[0]==='pitch'))LGT.tools.push(['pitch','Pitch','Click an audio clip: its sung or played notes show on the clip, drag them up or down to retune','M2 11c2 0 2-4 4-4s2 4 4 4 2-4 4-4M3 14h10'])}catch(e){}
{const _la=lgtAct;lgtAct=function(tool,e,x,y){if(tool!=='pitch')return _la.apply(this,arguments);const H=arrHit(x,y);if(H&&H.c&&!H.c.notes&&H.c.buf){cptEnter(H.c);return true}return false}}
{const _ci=cdmItems;cdmItems=function(t,c){const L=_ci.apply(this,arguments);try{if(cptOk()&&c&&!c.notes&&c.buf)return[...L,{label:'Pitch on the clip',sub:'drag sung or played notes up or down right on the clip',act:()=>cptEnter(c)}]}catch(e){}return L}}
try{if(UI.cptX!==false){SCA.push({id:'cpt.tool',g:'edit',l:'Pitch tool: retune the notes of the selected audio clip right on the clip',d:'',ic:'M2 11c2 0 2-4 4-4s2 4 4 4 2-4 4-4',run:()=>{if(CPT.on){cptLeave();return}const f=selC&&findClip(selC);if(f&&!f.c.notes)cptEnter(f.c);else toast('Select an audio clip first.')}});SCM.set('cpt.tool',SCA[SCA.length-1])}}catch(e){}
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-cpea="clip"]');if(!b||!CDV.shown)return;e.stopImmediatePropagation();const f=findClip(CDV.shown);if(f)cptEnter(f.c)},true);
{const st=document.createElement('style');st.textContent='#cptBar{position:absolute;z-index:30;display:flex;align-items:center;gap:4px;height:32px;box-sizing:border-box;padding:0 5px;border-radius:16px;background:#1a1f30;border:1px solid rgba(255,255,255,.14);font:500 11.5px Inter,Arial,sans-serif;white-space:nowrap}#cptBar[hidden]{display:none}#cptBar button{all:unset;cursor:pointer;height:22px;line-height:20px;box-sizing:border-box;padding:0 10px;border-radius:11px;color:#cfd6e6;background:rgba(255,255,255,.05);border:1px solid rgba(255,255,255,.08)}#cptBar button:hover{background:rgba(255,255,255,.11)}#cptBar button.on,#cptBar button.done{color:#ffe39a;background:'+CPTY+'.22);border-color:'+CPTY+'.7);font-weight:700}#cptBar i{width:1px;height:16px;margin:0 3px;background:rgba(255,255,255,.12)}#cptBar .cptw{padding:0 10px;color:#8d97ad}body.fxmin #cptBar{display:none}#fxin .cpedev .cpeonc{margin-left:auto;padding:0 8px;font-size:11px}#fxin .cpedev .cpeonc+.cpebig{margin-left:4px}';document.head.appendChild(st)}
window.CPT_HOOKS={enter:cptEnter,leave:cptLeave,state:()=>({on:CPT.on,c:CPT.c&&CPT.c.id,mode:CPT.mode,G:CPT.G,v:CPT.v}),hit:cptHit,act:cptAct,time:cptTime,pen:cptPenAt};
/* ===== end of task CPT ===== */
