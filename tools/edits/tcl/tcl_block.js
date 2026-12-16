/* ===== task TCL (Ilja, 16 Dec 2026, 04:30 Brussels): FL-style cut line for the Scissors tool, slide-to-glue for the Glue tool.
   Scissors (as the left- or the right-click tool): press and hold = a vertical cut line at the pointer that follows the arrangement
   snap (Alt: free). Left/right slides it, up/down stretches it over more tracks; release cuts every clip the line crosses at that
   time, one undo step. Escape cancels. A plain click cuts the clip under the pointer, as before.
   Glue: press and slide over clips (left/right, up/down): every clip the pointer passes is marked; release glues the marked clips
   of each track into one (MIDI: notes joined; audio: rendered by ftX6Glue), one undo step for the stroke. A plain click joins the
   clip with the next one, as before.
   Only lgtAct is wrapped (the tool dispatcher itself is not touched). Drawn inside akDraw: no loop, no timer, no canvas of its
   own; frames are asked for only while a stroke is held and something changed. UI.tclX=false = the old click behaviour. ===== */
const TCL={s:null,end:0};
function tclRow(y){return clamp(trackAt(y-AY+V.y),0,Math.max(0,S.tracks.length-1))}
function tclB(x,alt){return Math.max(0,snapA(V.x+(x-X0)/V.ppb,alt))}
function tclRows(s){return rowsOf(Math.min(s.r0,s.r1),Math.max(s.r0,s.r1))}
function tclHits(s){const o=[];for(const t of tclRows(s))for(const c of t.clips)if(s.b>c.start+.01&&s.b<c.start+c.len-.01)o.push({t,c});return o}
function tclClipAt(x,y){if(y<AY||x<X0)return null;const yy=y-AY+V.y,i=trackAt(yy),t=S.tracks[i];if(!t||HIDT.has(t)||yy<TRY[i]||yy-TRY[i]>=lgzTh(i))return null;
  const b=V.x+(x-X0)/V.ppb;for(let k=t.clips.length-1;k>=0;k--){const c=t.clips[k];if(b>=c.start&&b<c.start+c.len)return{t,c}}return null}
{const _a=lgtAct;lgtAct=function(tool,e,x,y){if(UI.tclX===false||(tool!=='scissors'&&tool!=='glue'))return _a.apply(this,arguments);
  if(tool==='scissors'){const r=tclRow(y);TCL.s={k:'cut',r0:r,r1:r,b:tclB(x,e.altKey),btn:e.button,pid:e.pointerId}}
  else{const h=tclClipAt(x,y);TCL.s={k:'glue',set:new Map(),first:h,x0:x,y0:y,lx:x,ly:y,moved:false,btn:e.button,pid:e.pointerId};if(h)TCL.s.set.set(h.c,h.t)}
  try{arr.setPointerCapture(e.pointerId)}catch(_){}dirty=true;return true}}
addEventListener('pointermove',e=>{const s=TCL.s;if(!s||e.pointerId!==s.pid)return;const{x,y}=arrPt(e);
  if(s.k==='cut'){const r=tclRow(y),b=tclB(x,e.altKey);if(r!==s.r1||b!==s.b){s.r1=r;s.b=b;dirty=true}return}
  if(!s.moved&&Math.hypot(x-s.x0,y-s.y0)>3)s.moved=true;const dx=x-s.lx,dy=y-s.ly,n=Math.min(200,Math.max(1,Math.ceil(Math.hypot(dx,dy)/4)));
  for(let i=1;i<=n;i++){const h=tclClipAt(s.lx+dx*i/n,s.ly+dy*i/n);if(h&&!s.set.has(h.c))s.set.set(h.c,h.t)}s.lx=x;s.ly=y;dirty=true},{passive:true});
function tclEnd(cancel){const s=TCL.s;if(!s)return;TCL.s=null;TCL.end=performance.now();if(s.btn===2)LGT.noCtx=TCL.end;dirty=true;try{arr.releasePointerCapture(s.pid)}catch(_){}
  if(cancel)return;if(s.k==='cut')tclCut(s);else tclGlue(s)}
addEventListener('pointerup',e=>{if(TCL.s&&e.pointerId===TCL.s.pid)tclEnd(false)},true);
addEventListener('pointercancel',e=>{if(TCL.s&&e.pointerId===TCL.s.pid)tclEnd(true)},true);
addEventListener('keydown',e=>{if(TCL.s&&e.key==='Escape'){e.preventDefault();e.stopImmediatePropagation();tclEnd(true)}},true);
addEventListener('contextmenu',e=>{if(e.target===arr&&(TCL.s||performance.now()-TCL.end<700)){e.preventDefault();e.stopImmediatePropagation()}},true);
function tclCut(s){const L=tclHits(s);if(!L.length)return;pushUndo();for(const t of tclRows(s))cutAt(t,s.b);
  CUTFX={b:s.b,r0:Math.min(s.r0,s.r1),r1:Math.max(s.r0,s.r1),t:performance.now()};changed(true);dirty=true}
function tclGlueMidi(t,cs){cs=cs.slice().sort((p,q)=>p.start-q.start);const c=cs[0],o0=c.off||0;let e=c.start+c.len;for(const n of cs)e=Math.max(e,n.start+n.len);
  /* each piece keeps only the notes it shows (split pieces carry copies of every note); c's hidden notes outside the new length stay */
  const vis=(n,q)=>{const s=q.s-(n.off||0);return s>=-1e-6&&s<n.len-1e-6},out=(c.notes||[]).filter(q=>q.s<o0-1e-6||q.s>=o0+(e-c.start)-1e-6);
  for(const n of cs){const d=n.start-c.start;for(const q of n.notes||[])if(vis(n,q))out.push({...q,s:q.s-(n.off||0)+d+o0})}
  c.notes=out;c.len=+(e-c.start).toFixed(6);t.clips=t.clips.filter(k=>!cs.includes(k)||k===c)}
async function tclGlue(s){
  if(s.set.size<2){const h=s.first||(s.set.size?(([[c,t]])=>({t,c}))([...s.set]):null);if(h)lgtGlue(h.t,h.c);return}
  const G=new Map();for(const[c,t] of s.set){if(!t.clips.includes(c))continue;const k=t.id+(c.notes?'|m':'|a');if(!G.has(k))G.set(k,{t,cs:[],m:!!c.notes});G.get(k).cs.push(c)}
  const gs=[...G.values()].filter(g=>g.cs.length>=2);if(!gs.length){toast('Slide over two or more clips on the same track to glue them.');return}
  const mine=new Set();let first=null,n=0,cl=0;const mark=()=>{const u=UNDO[UNDO.length-1];if(u&&!mine.has(u)){mine.add(u);if(!first)first=u}};
  const mi=gs.filter(g=>g.m);if(mi.length){pushUndo();mark();for(const g of mi){tclGlueMidi(g.t,g.cs);n++;cl+=g.cs.length}changed(true);dirty=true}
  for(const g of gs)if(!g.m){if(await ftX6Glue(g.t,g.cs)){mark();n++;cl+=g.cs.length}}
  if(mine.size>1)UNDO=UNDO.filter(u=>u===first||!mine.has(u));/* one undo step for the whole stroke */
  selC=null;SELCS.clear();dirty=true;/* a tool just acts, it selects nothing (task RCT) */
  if(n)toast(n>1?cl+' clips glued on '+n+' tracks. Undo splits them again.':cl+' clips are one clip now. Undo splits them again.')}
function tclDraw(g,w,h){const s=TCL.s;g.save();g.beginPath();g.rect(X0,AY,w-X0,h-AY);g.clip();g.font='600 10px Inter,system-ui,sans-serif';let tx,lx,ly;
  if(s.k==='cut'){const r0=Math.min(s.r0,s.r1),r1=Math.max(s.r0,s.r1),x=Math.round(X0+(s.b-V.x)*V.ppb)+.5,y1=AY+TRY[r0]-V.y,y2=AY+TRY[r1]+lgzTh(r1)-V.y,L=tclHits(s);
    g.fillStyle='rgba(255,255,255,.07)';g.fillRect(X0,y1,w-X0,y2-y1);
    g.lineCap='butt';g.strokeStyle='rgba(0,0,0,.6)';g.lineWidth=3.5;g.beginPath();g.moveTo(x,y1);g.lineTo(x,y2);g.stroke();g.strokeStyle='#fff';g.lineWidth=1.5;g.beginPath();g.moveTo(x,y1);g.lineTo(x,y2);g.stroke();
    g.fillStyle='#fff';g.beginPath();g.moveTo(x-5,y1);g.lineTo(x+5,y1);g.lineTo(x,y1+6);g.fill();g.beginPath();g.moveTo(x-5,y2);g.lineTo(x+5,y2);g.lineTo(x,y2-6);g.fill();
    g.fillStyle='#f5c84c';for(const{t,c} of L){const i=S.tracks.indexOf(t);if(i<0||HIDT.has(t))continue;const G=clipGeom(i,c);g.fillRect(x-3,G.y+1,6,2);g.fillRect(x-3,G.y+G.h-3,6,2)}
    const p=barPos(s.b+1e-6);tx=(L.length?'Cut '+L.length+(L.length>1?' clips':' clip'):'No clip on the line')+'  ·  '+(p.bar+1)+'.'+(Math.floor(p.inBar+1e-6)+1)+(p.inBar%1>1e-4?'.'+(Math.round((p.inBar%1)*4)+1):'');lx=x+8;ly=Math.max(y1,AY)+4}
  else{g.strokeStyle='#f5c84c';g.lineWidth=2;for(const[c,t] of s.set){const i=S.tracks.indexOf(t);if(i<0||HIDT.has(t))continue;const G=clipGeom(i,c);if(G.x>w||G.x+G.w<X0)continue;g.fillStyle='rgba(245,200,76,.16)';g.fillRect(G.x,G.y,G.w,G.h);g.strokeRect(G.x+1,G.y+1,Math.max(1,G.w-2),G.h-2)}
    if(!s.moved){g.restore();return}tx=s.set.size?'Glue '+s.set.size+(s.set.size>1?' clips':' clip'):'Slide over clips to glue';lx=s.lx+14;ly=s.ly+10}
  const tw=g.measureText(tx).width+12;lx=Math.min(lx,w-tw-4);g.fillStyle='rgba(8,12,22,.88)';rr(g,lx,ly,tw,17,4);g.fill();g.fillStyle='#fff';g.fillText(tx,lx+6,ly+12);g.restore()}
{const _d=akDraw;akDraw=function(g,w,h){const r=_d.apply(this,arguments);if(TCL.s)try{tclDraw(g,w,h)}catch(e){console.error('TCL',e)}return r}}
try{for(const o of LGT.tools){if(o[0]==='scissors')o[2]='Click a clip to cut it, or hold and drag: a cut line that follows the snap; drag up or down over more tracks, release to cut (Alt: no snap)';if(o[0]==='glue')o[2]='Click a clip to join it with the next one, or press and slide over several clips (also across tracks) to glue them'}}catch(e){}
window.TCL_HOOKS={state:()=>TCL.s&&{k:TCL.s.k,r0:TCL.s.r0,r1:TCL.s.r1,b:TCL.s.b,n:TCL.s.set?TCL.s.set.size:0}};
/* ===== end task TCL ===== */
