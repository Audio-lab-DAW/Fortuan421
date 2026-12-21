/* ===== task CPH (Ilja, 21 Dec 2026): Capture keeps what you played instead of scrolling it away =====
   MIDI lane: the track's own play clock (cpxClk, moves only while you play), the last 1,000 notes, wheel/trackpad scrolls back.
   Sound lane: the buffer stops writing after 1.5 s of silence (worklet), positions are counted in written samples (RBUF.g).
   A chosen part of the MIDI lane drags straight onto the arrangement (same ghost as the Capture button). */
const CPH={max:1000,mo:0};
function cphSr(){return ctx&&ctx.sampleRate||48000}
function cphWin(){return RBUF.sec*1000}
function cphVt(now){const t=c3Track();return t?cpxClk(t.id,now||performance.now()).vt:0}
function cphG(now){const G=RBUF.g||0;if(!RBUF.act||!C3.ts)return G;const n=RBUF.peaks&&RBUF.peaks.length||300;return G+Math.min(3*RBUF.sec*cphSr()/n,Math.max(0,((now||performance.now())-C3.ts)/1000*cphSr()))}
function cphBack(vt){const ns=c3Notes(),t=c3Track();if(!ns.length||!t)return 0;return Math.max(0,vt-ns[0].cv[t.id][0]-cphWin()*.9)}
c3Notes=function(){const t=c3Track();if(!t)return[];const out=[];for(let i=RETRO.notes.length-1;i>=0&&out.length<CPH.max;i--){const n=RETRO.notes[i];if(n.cv&&n.cv[t.id]&&n.tr.includes(t.id))out.push(n)}return out.reverse()};
c3SelNotes=function(){const s=C3.sel.midi,t=c3Track();if(!s||!t)return[];const a=Math.min(s.a,s.b),b=Math.max(s.a,s.b);return c3Notes().filter(n=>{const v=n.cv[t.id];return v[0]>=a&&v[0]<=b})};
function cphLabels(){if(!CAPP)return;const t=c3Track(),win=cphWin(),mo=CPH.mo;for(const e of CAPP.querySelectorAll('.c3am'))e.textContent='-'+c3Fmt((win+mo)/1000);const a1=CAPP.querySelector('.c3lane[data-k="midi"] .c3a1');if(a1)a1.textContent=mo>500?'-'+c3Fmt(mo/1000):'now';
  const s=C3.sel.snd,bs=CAPP.querySelector('[data-c3="snd"] .c3kt');if(s&&bs)bs.textContent='Keep '+c3Fmt(Math.abs(s.b-s.a)/cphSr());const sa=CAPP.querySelector('.c3lane[data-k="snd"] .c3a1');if(sa)sa.textContent=RBUF.src&&!RBUF.act?'waiting':'now'}
{const _cp=capPaint;capPaint=function(){const r=_cp.apply(this,arguments);cphLabels();return r}}
{const _ss=capSetSec;capSetSec=function(){C3.sel.snd=null;RBUF.g=0;RBUF.peaks=null;return _ss.apply(this,arguments)}}
c3Wire=function(cv){const k=cv.dataset.k,fr=e=>{const r=cv.getBoundingClientRect();return clamp((r.right-e.clientX)/r.width,0,1)},
    at=e=>k==='midi'?cphVt()-CPH.mo-fr(e)*cphWin():cphG()-fr(e)*RBUF.sec*cphSr(),
    inSel=e=>{const s=C3.sel[k];if(!s||k!=='midi'||!c3SelNotes().length)return false;const v=at(e);return v>=Math.min(s.a,s.b)&&v<=Math.max(s.a,s.b)};
  if(k==='midi')cv.title='Drag across to choose notes, then drag the chosen notes onto the arrangement. Scroll to look further back.';
  cv.addEventListener('pointerdown',e=>{if(e.button!==0)return;e.preventDefault();cv.setPointerCapture(e.pointerId);
    if(inSel(e)){C3.dr={k,x0:e.clientX,y0:e.clientY,out:true,on:false};return}const v=at(e);C3.dr={k,x0:e.clientX,a:v,moved:false};C3.sel[k]={a:v,b:v};capPaint()});
  cv.addEventListener('pointermove',e=>{const D=C3.dr;if(!D||D.k!==k){if(k==='midi')cv.style.cursor=inSel(e)?'grab':'';return}
    if(D.out){if(!D.on&&Math.hypot(e.clientX-D.x0,e.clientY-D.y0)>6){const C=capBuild(c3SelNotes()),t=c3Track();if(!C){C3.dr=null;return}if(t&&t.kind==='inst')C.src=t;D.on=capDragStart(e,C);if(D.on&&CAPP)CAPP.style.visibility='hidden'}else if(D.on)capDragMove(e);return}
    if(Math.abs(e.clientX-D.x0)>3)D.moved=true;C3.sel[k]={a:D.a,b:at(e)};C3.pt++;if(C3.pt%3===0)capPaint()});
  const up=e=>{const D=C3.dr;if(!D||D.k!==k)return;C3.dr=null;if(D.out){if(D.on){if(CAPP)CAPP.style.visibility='';capDragEnd(e);capClose()}return}if(!D.moved)C3.sel[k]=null;capPaint()};
  cv.addEventListener('pointerup',up);cv.addEventListener('pointercancel',()=>{const D=C3.dr;C3.dr=null;if(D&&D.on&&CAPDRAG){CAPDRAG.gh.remove();CAPDRAG=null;dirty=true}if(CAPP)CAPP.style.visibility=''});
  cv.addEventListener('dblclick',()=>{C3.sel[k]=null;if(k==='midi')CPH.mo=0;capPaint()});
  if(k==='midi')cv.addEventListener('wheel',e=>{e.preventDefault();const r=cv.getBoundingClientRect(),d=Math.abs(e.deltaX)>Math.abs(e.deltaY)?-e.deltaX:e.deltaY,px=d*(e.deltaMode===1?16:1);CPH.mo=clamp(CPH.mo+px/Math.max(1,r.width)*cphWin(),0,cphBack(cphVt()));cphLabels()},{passive:false})};
c3Sel=function(g,w,h,now,k,col){const s=C3.sel[k];if(!s)return;let X;if(k==='midi'){if(!c3Track())return;const R=cphVt(now)-CPH.mo,win=cphWin();X=v=>w-(R-v)/win*w}else{const G=cphG(now),n=RBUF.sec*cphSr();X=v=>w-(G-v)/n*w}
  const x0=X(Math.min(s.a,s.b)),x1=X(Math.max(s.a,s.b));g.fillStyle='rgba(0,0,0,.45)';g.fillRect(0,0,Math.max(0,x0),h);g.fillRect(x1,0,Math.max(0,w-x1),h);
  g.fillStyle=col.replace('1)','.12)');g.fillRect(x0,0,x1-x0,h);g.fillStyle=col;g.fillRect(Math.round(x0),0,1.5,h);g.fillRect(Math.round(x1)-1,0,1.5,h)};
c3DrawMidi=function(now){const c=c3Ctx('midi');if(!c)return;const{g,w,h}=c,t=c3Track(),win=cphWin();c3Grid(g,w,h,now);
  const msg=m=>{g.fillStyle='rgba(255,255,255,.28)';g.font='11px Inter,system-ui,sans-serif';g.textAlign='center';g.fillText(m,w/2,h/2+4);g.textAlign='left'};
  if(!t){msg('Select an instrument track');return}const vt=cphVt(now);CPH.mo=clamp(CPH.mo,0,cphBack(vt));const R=vt-CPH.mo,X=v=>w-(R-v)/win*w,ns=c3Notes(),vis=[];
  for(const n of ns){const v=n.cv[t.id];if(v[1]<R-win||v[0]>R)continue;vis.push({p:n.p,a:v[0],b:v[1],u:n.u})}
  for(const L of LIVE.values())if(L&&L.cv&&L.cv[t.id]!=null&&L.hs&&L.hs.some(x=>x.t&&x.t.id===t.id))vis.push({p:L.p,a:L.cv[t.id],b:vt});
  if(!vis.length){msg(ns.length?'Scroll to see your notes':'Notes you play on '+t.name+' appear here');return}
  let lo=127,hi=0;for(const n of vis){if(n.p<lo)lo=n.p;if(n.p>hi)hi=n.p}if(hi-lo<12){const m=(hi+lo)/2;lo=Math.floor(m-6);hi=Math.ceil(m+6)}const rh=Math.max(1.5,Math.min(5,(h-8)/(hi-lo+1))),Y=p=>4+(hi-p)/(hi-lo+1)*(h-8);
  for(const n of vis){const x0=X(n.a),x1=X(n.b);g.fillStyle=n.u?'rgba(62,207,142,.35)':'rgba(62,207,142,.95)';g.fillRect(x0,Y(n.p),Math.max(2,x1-x0),rh);g.fillStyle='rgba(210,255,235,.9)';g.fillRect(x0,Y(n.p),1,rh)}
  c3Sel(g,w,h,now,'midi','rgba(62,207,142,1)')};
c3DrawSnd=function(now){const c=c3Ctx('snd');if(!c)return;const{g,w,h}=c;c3Grid(g,w,h,now);const P=RBUF.peaks,mid=h/2;
  if(!RBUF.src||!P||!P.length){g.fillStyle='rgba(255,255,255,.28)';g.font='11px Inter,system-ui,sans-serif';g.textAlign='center';g.fillText(RBUF.src?'Listening…':'The sound buffer is off',w/2,mid+4);g.textAlign='left';return}
  const n=P.length,cw=w/n,sh=(cphG(now)-(RBUF.g||0))/(RBUF.sec*cphSr())*w,gr=g.createLinearGradient(0,0,0,h);gr.addColorStop(0,'rgba(255,138,128,.95)');gr.addColorStop(.5,'rgba(255,90,90,.75)');gr.addColorStop(1,'rgba(255,138,128,.95)');g.fillStyle=gr;
  g.beginPath();g.moveTo(-sh,mid);for(let i=0;i<n;i++){const a=Math.min(1,Math.pow(P[i],.7))*(mid-3);g.lineTo(i*cw+cw/2-sh,mid-a)}g.lineTo(w,mid);for(let i=n-1;i>=0;i--){const a=Math.min(1,Math.pow(P[i],.7))*(mid-3);g.lineTo(i*cw+cw/2-sh,mid+a)}g.closePath();g.fill();
  g.fillStyle='rgba(255,200,190,.35)';g.fillRect(0,mid-.5,w,1);const f=Math.min(1,RBUF.fill||0);if(f<1){g.fillStyle='rgba(0,0,0,.35)';g.fillRect(0,0,w*(1-f),h)}c3Sel(g,w,h,now,'snd','rgba(255,110,100,1)')};
c3KeepSound=async function(){if(!RBUF.node||!RBUF.src){toast('Turn on the sound buffer first.');return}const s=C3.sel.snd,sr=ctx.sampleRate,G=RBUF.g||0,fill=Math.min(RBUF.sec,(RBUF.fill||0)*RBUF.sec);
  const aAgo=s?Math.min(fill,(G-Math.min(s.a,s.b))/sr):fill,bAgo=s?Math.max(0,(G-Math.max(s.a,s.b))/sr):0;if(aAgo-bAgo<.05){toast('That part is too short to keep.');return}
  const d=await new Promise(res=>{CAPRES=res;RBUF.node.port.postMessage({t:'get',n:Math.ceil(aAgo*sr)})});if(!d.L.length){toast('The buffer is still empty.');return}
  const cut=Math.min(d.L.length,Math.round(bAgo*sr)),L=d.L.subarray(0,d.L.length-cut),Rr=d.R.subarray(0,d.R.length-cut);if(!L.length){toast('Nothing was kept in that part.');return}
  let pk=0;for(let i=0;i<L.length;i+=7)pk=Math.max(pk,Math.abs(L[i]),Math.abs(Rr[i]));if(pk<1e-4){toast('That part is silent: nothing to keep.');return}
  const buf=ctx.createBuffer(2,L.length,sr);buf.copyToChannel(L,0);buf.copyToChannel(Rr,1);const id=addBuf(buf),lenB=buf.duration*S.bpm/60,start=Math.max(0,play.on&&RBUF.act?curDisp()-(L.length/sr+bAgo)*S.bpm/60:pos);
  pushUndo();const cur=curT(),at=cur&&S.tracks.includes(cur)?S.tracks.indexOf(cur)+1:S.tracks.length,nt=mkTrack('audio',null,RBUF.src==='in'?'Captured input':'Captured mix');S.tracks.splice(at,0,nt);
  nt.clips.push(mkClip({start,len:lenB,name:(RBUF.src==='in'?'Input':'Mix')+' · '+c3Fmt(buf.duration),buf:id,dur:buf.duration,gain:0,fi:0,fo:0}));selectTrack(nt.id);changed(true);toast(`Kept ${c3Fmt(buf.duration)} of sound as a clip on a new track.`)};
/* ===== end task CPH ===== */
