/* ===== task TLA (10 Dec 2026, Ilja): Touch / Latch automation recording with glide back, segment shapes menu, trim handle ===== */
/* record modes (UI.autoMode): 'write' = as before (writes while a control moves), 'touch' = writes while the hand is on the control
   (mouse held, a Push 1 knob touched, or a MIDI knob still turning in the last 0.4 s), then glides back to the old line over UI.autoGlide ms;
   'latch' = from the first move it keeps writing the last value until playback stops. Right-click the record button to pick. */
var TL={a:new Map(),ptr:false,in:0,T:null};
addEventListener('pointerdown',()=>{TL.ptr=true},true);
for(const ev of['pointerup','pointercancel','blur'])addEventListener(ev,()=>{TL.ptr=false},true);
function tlMode(){const m=UI.autoMode;return m==='touch'||m==='latch'?m:'write'}
function tlPush(){try{for(const d of CTL.devs.values()){const G=d&&d.p1g;if(G&&G.t&&G.t.some(k=>k!=='pos'))return true}}catch(e){}return false}
/* the first move of a pass keeps a copy of the old line (the glide target) and punches in cleanly: a dot on the old line just before it */
{const _p=paRec;paRec=function(id,n,now){
  try{if(!TL.in&&play.on&&tlMode()!=='write'){const a=TL.a.get(id);if(a)a.t=now;else{const P=(S.pauto||{})[id]||[],old=P.map(q=>Object.assign({},q)),b=curDisp()-.02,s=PASESS.get(id);
    TL.a.set(id,{t:now,old});if(P.length&&b>0&&!(s&&now-s.t<=350)&&!P.some(q=>Math.abs(q.b-b)<.02)){P.push({b,v:envAt(old,b,n)});P.sort((x,z)=>x.b-z.b)}}}}catch(e){console.error('task TLA',e)}
  return _p.apply(this,arguments)};try{Object.defineProperty(paRec,'name',{value:'paRec'})}catch(e){}}
/* glide from the released value back to the old line: the old points in (b, b+glide) go, one point lands on the old line */
function tlGlide(id,a){const s=PASESS.get(id),pts=(S.pauto||{})[id];if(!s||!pts)return;const b=s.b,n=PALAST.get(id),G=Math.max(0,+(UI.autoGlide??250)||0)/1000*(S.bpm||120)/60;
  s.t=0;if(G<1e-4||n==null||!a.old.length)return;const tv=envAt(a.old,b+G,n);if(Math.abs(tv-n)<1e-4&&!a.old.some(q=>q.b>b&&q.b<b+G))return;
  for(let i=pts.length-1;i>=0;i--)if(pts[i].b>b+1e-6&&pts[i].b<b+G+1e-6)pts.splice(i,1);
  pts.push({b:b+G,v:tv});pts.sort((x,z)=>x.b-z.b);dirty=true;try{const t=paOwner(id);uvATouch('p:'+id,t)}catch(e){}}
function tlTick(now){const m=tlMode();if(!play.on||m==='write'){if(TL.a.size)TL.a.clear();return}if(!TL.a.size)return;
  const held=TL.ptr||tlPush();
  for(const[id,a]of TL.a){const e=PAREG.get(id),n=PALAST.get(id);if(!e||n==null||!S.pauto||!S.pauto[id]||!paArmed(e.owner)){TL.a.delete(id);continue}
    if(m==='latch'||held||now-a.t<400){if(now-a.t>=25){TL.in=1;try{paRec(id,n,now)}finally{TL.in=0}}}
    else{TL.a.delete(id);tlGlide(id,a)}}}
function tlBadge(){const b=$('#bAR');if(!b)return;const m=tlMode();if(m==='write')b.removeAttribute('data-tl');else b.dataset.tl=m==='touch'?'T':'L';
  b.title='Record automation ('+({write:'Write',touch:'Touch',latch:'Latch'})[m]+'). When on, moving any control in the DAW (fader, knob, pan, device setting) writes an automation lane for it on its track, and it plays back. Right-click: Write, Touch or Latch, and the glide back time.'}
function tlModeMenu(x,y){const m=tlMode(),g=+(UI.autoGlide??250),set=k=>{UI.autoMode=k;TL.a.clear();saveUI();tlBadge();toast('Automation record mode: '+({write:'Write',touch:'Touch',latch:'Latch'})[k])};
  openMenu(x,y,[{head:'Automation record mode'},
    {label:'Write',check:m==='write',sub:'Writes while you move a control. When you stop moving, the old line plays again (as before).',act:()=>set('write')},
    {label:'Touch',check:m==='touch',sub:'Writes while your hand is on the control (mouse held, Push knob touched). On release it glides back to the old line.',act:()=>set('touch')},
    {label:'Latch',check:m==='latch',sub:'Starts when you move a control and keeps writing its last value until playback stops.',act:()=>set('latch')},
    {head:'Glide back after Touch'},...[[0,'Off (jump back)'],[100,'100 ms'],[250,'250 ms'],[500,'500 ms'],[1000,'1 second']].map(([v,l])=>({label:l,check:g===v,act:()=>{UI.autoGlide=v;saveUI();toast('Glide back: '+l)}}))])}
{const b=$('#bAR');if(b){b.addEventListener('contextmenu',e=>{e.preventDefault();e.stopPropagation();tlModeMenu(e.clientX,e.clientY)});setTimeout(tlBadge,0)}
  const st=document.createElement('style');st.textContent='#bAR[data-tl]::after{content:attr(data-tl);position:absolute;right:-5px;bottom:-5px;min-width:7px;height:8px;padding:0 1px;border-radius:3px;background:#e07a7f;color:#14151a;font:700 7px/8px Inter,system-ui,sans-serif;text-align:center;pointer-events:none}';document.head.appendChild(st)}

/* segment shapes: right-click a parameter lane between two dots (not on a dot) for Curve, Hold, S-curve, Stairs, Sine wave or Pulse.
   When the segment's dot is selected, every selected dot's segment gets the shape. */
function tlSeg(x,y){if(x<X0)return null;const LA=laneAt(x,y);if(!LA||!LA.k.startsWith('p:'))return null;const id=LA.k.slice(2),pts=(S.pauto||{})[id]||[];if(pts.length<2)return null;
  const b=V.x+(x-X0)/V.ppb;let i=pts.findIndex(q=>q.b>b);if(i<1)return null;return{id,LA,pts,a:pts[i-1],z:pts[i]}}
function tlShapeMenu(cx,cy,G){const{id,pts,a}=G,sel=uvAInSel(id)&&PSEL.set.has(a)?[...PSEL.set].filter(q=>q!==pts[pts.length-1]&&pts.includes(q)):[a],cur=a.s||'',t=paOwner(id);
  const put=k=>{pushUndo();for(const q of sel){if(k){if(q.s!==k)q.c=0;q.s=k}else{delete q.s;q.c=0}}dirty=true;try{uvATouch('p:'+id,t)}catch(e){}changed(false)};
  const more=d=>{pushUndo();for(const q of sel)if(q.s)q.c=Math.round(clamp((+q.c||0)+d*(q.s==='st'?1/3:q.s==='sc'?.2:2/7),-1,1)*1000)/1000;dirty=true;try{uvATouch('p:'+id,t)}catch(e){}changed(false)};
  const it=[{head:sel.length>1?'Shape of '+sel.length+' segments':'Segment shape'},{label:'Curve',check:!cur,sub:'A straight or bent line (drag the diamond to bend it).',act:()=>put('')}];
  for(const k of Object.keys(TLSH))it.push({label:TLSH[k],check:cur===k,act:()=>put(k)});
  if(cur){const w=cur==='st'?'steps':cur==='sc'?'steep':cur==='h'?'':'waves';if(w)it.push('-',{label:cur==='sc'?'Steeper':'More '+w,act:()=>more(1)},{label:cur==='sc'?'Softer':'Fewer '+w,act:()=>more(-1)})}
  openMenu(cx,cy,it)}
addEventListener('contextmenu',e=>{if(e.target!==arr||(RS&&!RS.fake)||performance.now()-RSEND<450)return;const{x,y}=arrPt(e);const H=paHit(x,y);if(!H||H.i>=0)return;const G=tlSeg(x,y);if(!G)return;
  e.preventDefault();e.stopImmediatePropagation();tlShapeMenu(e.clientX,e.clientY,G)},true);

/* trim (Ilja, 10 Dec): a small handle just LEFT of each automation's first dot, outside the line, in the lane's colour, joined to the
   first dot by a short stub. Every parameter lane and every clip's envelope has one. Drag it up or down and the whole line moves
   (Shift: stretch from its middle). One undo step per drag. Handles sit at song positions, never screen positions: the arrangement's
   tile cache copies by song position (v1.061 ghosted). Before the song start a handle may sit in the empty space. */
/* every handle of lane j of track t (top = lane top on screen): parameter lane = one, clip envelope lane = one per clip with dots */
/* size and visibility follow the dots (lfAutoDot): smaller zoomed out, a bit larger zoomed in, gone when the dots fade out */
function tlHK(){const D=lfAutoDot();return{k:clamp(D.r/2.6,.6,1.5),a:D.a}}
function tlLaneHs(t,k,top,w){const out=[],K=tlHK().k,dx=4.5*K+4.5,vy=v=>top+3+(1-v)*(LH-6),Y=v=>clamp(vy(v),top+8,top+LH-8);
  if(k.startsWith('p:')){const id=k.slice(2),pts=(S.pauto||{})[id];if(pts&&pts.length){const x=X0+(pts[0].b-V.x)*V.ppb;out.push({t,k,id,pts,x:x-dx,fx:x,y:Y(pts[0].v),fy:vy(pts[0].v),off:aqoOff(id)})}}
  else for(const c of t.clips||[]){const pts=c.env&&c.env[k];if(!pts||!pts.length)continue;const x0=X0+(c.start-V.x)*V.ppb;if(x0+c.len*V.ppb<X0-20||x0>w+20)continue;const x=x0+pts[0].b*V.ppb;out.push({t,k,c,pts,x:x-dx,fx:x,y:Y(pts[0].v),fy:vy(pts[0].v),off:!!(c.envOff&&c.envOff[k])})}
  return out}
function tlEachLane(h,f){for(let i=0;i<S.tracks.length;i++){const t=S.tracks[i];if(!t.lanes||!t.lanes.length||HIDT.has(t))continue;t.lanes.forEach((k,j)=>{const top=AY+TRY[i]+V.th+j*LH-V.y;if(top>h||top+LH<AY)return;f(t,k,top)})}}
function tlHDraw(g,H,col){const on=TL.T&&TL.T.pts===H.pts,x=H.x,y=H.y,Z=tlHK(),K=Z.k;if(Z.a<=0&&!on)return;g.save();g.globalAlpha=on?1:Z.a;
  g.beginPath();g.moveTo(x+4.5*K,y);g.lineTo(H.fx-2,H.fy);g.strokeStyle=col;g.lineWidth=1.2;g.stroke();g.translate(x,y);g.scale(K,K);
  g.beginPath();g.roundRect?g.roundRect(-4.5,-8,9,16,4):g.rect(-4.5,-8,9,16);g.fillStyle=on?col:col+'33';g.fill();g.strokeStyle=col;g.lineWidth=1.2;g.stroke();
  g.beginPath();g.moveTo(-2.2,-2.5);g.lineTo(0,-4.8);g.lineTo(2.2,-2.5);g.moveTo(-2.2,2.5);g.lineTo(0,4.8);g.lineTo(2.2,2.5);g.strokeStyle=on?'#14151a':col;g.lineWidth=1.3;g.stroke();g.scale(1/K,1/K);g.translate(-x,-y);
  if(on&&TL.T.lab){g.font='600 10px Inter,system-ui,sans-serif';g.textBaseline='middle';const tw=g.measureText(TL.T.lab).width+8;g.fillStyle='rgba(14,15,20,.92)';g.fillRect(x-tw-8,y-7,tw,14);g.fillStyle='#fff';g.fillText(TL.T.lab,x-tw-4,y)}g.restore()}
/* nothing before the song start on parameter lanes: the line and fill begin at beat 0 */
{const _d=paDrawLane;paDrawLane=function(g,w,top,vy,LI,col){const x0=X0+(0-V.x)*V.ppb;if(x0>=w)return;g.save();if(x0>X0){g.beginPath();g.rect(x0,top,w-x0,LH);g.clip()}
  try{_d.apply(this,arguments)}finally{g.restore()}}}
/* after the lanes: the move grip on top of each clip envelope, then every trim handle (on top, so the clip clip-rects never cut them) */
{const _d=drawLanes;drawLanes=function(g,w,h){_d.apply(this,arguments);if(LH<18)return;try{tlEachLane(h,(t,k,top)=>{const col0=dsAutoCol(k);g.save();g.beginPath();g.rect(X0,top,w-X0,LH);g.clip();
    if(!k.startsWith('p:'))for(const c of t.clips||[]){const pts=c.env&&c.env[k];if(!pts||!pts.length)continue;const x0=Math.max(X0,X0+(c.start-V.x)*V.ppb),x1=Math.min(w,X0+(c.start+c.len-V.x)*V.ppb);if(x1<=x0)continue;
      const mv=TL.E&&TL.E.cur&&TL.E.cur.c===c&&TL.E.cur.k===k;const cc=c.envOff&&c.envOff[k]?'#8a8d96':col0;g.fillStyle=cc+(mv?'cc':'40');g.fillRect(x0,top+1,x1-x0,TLBH);g.fillStyle=cc;g.fillRect(x0,top+TLBH,x1-x0,1);
      if(x1-x0>30){g.save();g.beginPath();g.rect(x0,top,x1-x0,TLBH+1);g.clip();g.font='500 8px Inter,system-ui,sans-serif';g.textBaseline='middle';g.fillStyle=mv?'#14151a':'rgba(255,255,255,.85)';g.fillText(ENVNAME[k]||k,x0+4,top+1+TLBH/2);g.restore()}}
    for(const H of tlLaneHs(t,k,top,w))tlHDraw(g,H,H.off?'#8a8d96':col0);g.restore()})}catch(e){console.error('task TLA handles',e)}}}
/* a hidden handle cannot be grabbed (the dots still can) */
function tlTrimHit(x,y){const Z=tlHK();if(x<X0||LH<18||Z.a<.5)return null;const LA=laneAt(x,y);if(!LA)return null;for(const H of tlLaneHs(LA.t,LA.k,LA.top,1e9))if(Math.abs(x-H.x)<=4.5*Z.k+1&&Math.abs(y-H.y)<=8*Z.k+1)return H;return null}
/* the move grip: the top 6 px of a clip's envelope (like a clip's title), not on a dot */
/* the move bar on top of each clip envelope: 10 px, with the envelope's name (Ilja, 10 Dec) */
var TLBH=10;
function tlGripHit(x,y){if(x<X0||LH<18)return null;const LA=laneAt(x,y);if(!LA||LA.k.startsWith('p:')||y-LA.top>TLBH+1)return null;const b=V.x+(x-X0)/V.ppb,c=laneClip(LA.t,b);const pts=c&&c.env&&c.env[LA.k];if(!pts||!pts.length)return null;
  const x0=X0+(c.start-V.x)*V.ppb;if(y-LA.top<0||y-LA.top>TLBH+1)return null;if(pts.some(q=>Math.hypot(x0+q.b*V.ppb-x,LA.top+3+(1-q.v)*(LH-6)-y)<5))return null;return{LA,c,k:LA.k,pts,b}}
addEventListener('pointerdown',e=>{if(e.button!==0||e.target!==arr)return;const{x,y}=arrPt(e),H=tlTrimHit(x,y);
  if(H){e.preventDefault();e.stopImmediatePropagation();pushUndo();try{arr.setPointerCapture(e.pointerId)}catch(err){}const o=H.pts.map(q=>q.v),m=(Math.min(...o)+Math.max(...o))/2;TL.T={id:H.id,k:H.k,pts:H.pts,o,m,y0:y,t:H.t,lab:'0%'};arr.style.cursor='grabbing';TL.cur='grabbing';dirty=true;return}
  const G=tlGripHit(x,y);if(!G)return;e.preventDefault();e.stopImmediatePropagation();pushUndo();try{arr.setPointerCapture(e.pointerId)}catch(err){}
  TL.E={c:G.c,k:G.k,t:G.LA.t,p0:G.pts.map(q=>Object.assign({},q)),b0:G.b,x0:x,y0:y,go:false,cur:null,tmp:[]};arr.style.cursor='grabbing';TL.cur=''},true);
/* clip envelope move: the envelope follows the pointer to any clip on any track (lane under the pointer, else the same kind of lane,
   shown live on that track while dragging); Alt copies. Every move starts again from the copies taken at pointer down. */
function tlEnvMove(x,y,e){const E=TL.E;if(!E.go){if(Math.hypot(x-E.x0,y-E.y0)<4)return;E.go=true}
  if(E.cur){if(E.cur.pid){if(E.cur.orig)S.pauto[E.cur.pid]=E.cur.orig.map(q=>Object.assign({},q));else delete S.pauto[E.cur.pid]}else E.cur.c.env[E.cur.k]=E.cur.orig.map(q=>Object.assign({},q))}E.c.env[E.k]=E.p0.map(q=>Object.assign({},q));E.cur=null;
  const b=V.x+(x-X0)/V.ppb,ti=trackAt(y-AY+V.y),tt=S.tracks[ti];let k2=E.k,LA=laneAt(x,y);const onP=!!(LA&&LA.t===tt&&LA.k.startsWith('p:'));if(LA&&LA.t===tt&&!onP)k2=LA.k;
  for(const r of E.tmp.splice(0))if(r.t!==tt||r.k!==k2){r.t.lanes=r.t.lanes.filter(q=>q!==r.k);E.re=1}else E.tmp.push(r);
  if(!onP&&tt&&!HIDT.has(tt)&&tt.clips&&tt.clips.length&&!(tt.lanes||[]).includes(k2)){tt.lanes=[...(tt.lanes||[]),k2];E.tmp.push({t:tt,k:k2});E.re=1}
  if(E.re){E.re=0;layoutRows();renderHeaders()}
  const db=snapA(b-E.b0,false),tc=tt&&laneClip(tt,b);dirty=true;try{uvATouch(E.k,E.t)}catch(er){}
  /* onto a parameter lane of that track (e.g. Volume envelope onto a synth's knob): the dots go there at song positions, same 0..1 heights */
  if(onP){const pid=LA.k.slice(2),sh2=E.c.start+db,mv2=E.p0.map(q=>Object.assign({},q,{b:q.b+sh2})).filter(q=>q.b>=0);if(!mv2.length)return;if(!(e&&e.altKey))E.c.env[E.k]=[];S.pauto=S.pauto||{};const ex=S.pauto[pid];
    E.cur={pid,k:LA.k,t:tt,orig:ex?ex.map(q=>Object.assign({},q)):null};const lo=mv2[0].b,hi=mv2[mv2.length-1].b;S.pauto[pid]=[...(ex||[]).filter(q=>q.b<lo-1e-6||q.b>hi+1e-6),...mv2].sort((a,z)=>a.b-z.b);try{uvATouch(LA.k,tt)}catch(er){}return}
  if(!tc)return;
  const sh=E.c.start-tc.start+db,mv=E.p0.map(q=>Object.assign({},q,{b:q.b+sh})).filter(q=>q.b>=-1e-6&&q.b<=tc.len+1e-6);
  if(!(e&&e.altKey)&&!(tc===E.c&&k2===E.k))E.c.env[E.k]=[];
  const base=tc===E.c&&k2===E.k?[]:((tc.env&&tc.env[k2])||[]);E.cur={c:tc,k:k2,orig:base.map(q=>Object.assign({},q))};
  if(mv.length){const lo=mv[0].b,hi=mv[mv.length-1].b;tc.env=tc.env||{};tc.env[k2]=[...base.filter(q=>q.b<lo-1e-6||q.b>hi+1e-6),...mv].sort((a,z)=>a.b-z.b)}
  else{tc.env=tc.env||{};tc.env[k2]=base.slice()}
  try{uvATouch(k2,tt)}catch(er){}}
addEventListener('pointermove',e=>{if(TL.E){/* while an envelope is held only it moves: nothing else hears the pointer */e.stopImmediatePropagation();const{x,y}=arrPt(e);try{tlEnvMove(x,y,e)}catch(er){console.error('task TLA move',er)}arr.style.cursor='grabbing';return}
  const T=TL.T;if(!T){/* the hand only over the handle itself (Ilja): grab over a visible handle, move over an envelope's top bar, and our cursor is taken back as soon as the pointer leaves */
    if(e.target===arr&&!e.buttons){const{x,y}=arrPt(e),c=tlTrimHit(x,y)?'grab':tlGripHit(x,y)?'grab':'';if(c){arr.style.cursor=c;TL.cur=c;TL.curX=1}else if(TL.cur){if(arr.style.cursor===TL.cur)arr.style.cursor='';TL.cur=''}}return}
  const{y}=arrPt(e),dv=-(y-T.y0)/Math.max(1,LH-6);
  if(e.shiftKey){const k=Math.max(0,1+dv*2);T.pts.forEach((q,i)=>{q.v=clamp(T.m+(T.o[i]-T.m)*k,0,1)});T.lab='×'+k.toFixed(2)}
  else{T.pts.forEach((q,i)=>{q.v=clamp(T.o[i]+dv,0,1)});T.lab=(dv>=0?'+':'')+Math.round(dv*100)+'%'}
  dirty=true;try{uvATouch(T.k,T.t)}catch(err){}if(T.id)try{paPrev(T.id,envAt(T.pts,curDisp(),.5))}catch(err){}},true);
/* the lane's own hover code runs after ours and sets its pencil or hand: over a handle ours is put back last (bubble phase) */
addEventListener('pointermove',()=>{if(TL.curX&&TL.cur&&!TL.T&&!TL.E){arr.style.cursor=TL.cur}TL.curX=0});
addEventListener('pointerup',()=>{if(TL.E){const E=TL.E;TL.E=null;arr.style.cursor='';
    if(!E.go){/* a click on the grip: nothing moved */}else if(!E.cur){E.c.env[E.k]=E.p0;for(const r of E.tmp)r.t.lanes=r.t.lanes.filter(q=>q!==r.k);if(E.tmp.length){layoutRows();renderHeaders()}toast('Envelope not moved: drop it on a clip')}
    else{const n=E.cur.pid?' to '+paLabel(E.cur.pid):E.cur.c===E.c&&E.cur.k===E.k?'':' to '+(S.tracks.find(t=>(t.clips||[]).includes(E.cur.c))||{}).name;for(const r of E.tmp)if(E.cur.pid||r.k!==E.cur.k||!(r.t.clips||[]).includes(E.cur.c)){r.t.lanes=r.t.lanes.filter(q=>q!==r.k);layoutRows();renderHeaders()}if(n)toast('Envelope moved'+n)}
    dirty=true;changed(true);return}
  if(!TL.T)return;const T=TL.T;TL.T=null;arr.style.cursor='';TL.cur='';dirty=true;try{uvATouch(T.k,T.t)}catch(e){}changed(!T.id)},true);
/* ===== end of task TLA ===== */
