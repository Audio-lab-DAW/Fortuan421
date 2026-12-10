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

/* trim: a small handle on the line just right of the lane's first dot. Drag it up or down and the whole line moves with it
   (Shift: stretch it from its middle instead). One undo step per drag. It sits at a song position (not a screen position), so the
   arrangement's tile cache never copies it (v1.061 drew it at the screen's left edge: ghost copies when scrolled before the song start). */
function tlTrimPos(top,vy,pts){const b=Math.max(0,pts[0].b)+12/V.ppb,v=envAt(pts,b,.5);return{x:X0+(b-V.x)*V.ppb,y:clamp(vy(v),top+8,top+LH-8)}}
function tlTrimDraw(g,top,vy,LI,col){const pts=LI.pts;if(!pts||!pts.length||LH<18)return;const p=tlTrimPos(top,vy,pts),on=TL.T&&TL.T.id===LI.id;
  g.save();g.beginPath();g.roundRect?g.roundRect(p.x-5,p.y-8,10,16,4):g.rect(p.x-5,p.y-8,10,16);g.fillStyle=on?col:'rgba(14,15,20,.88)';g.fill();g.strokeStyle=col;g.lineWidth=1.2;g.stroke();
  g.beginPath();g.moveTo(p.x-2.5,p.y-2.5);g.lineTo(p.x,p.y-5);g.lineTo(p.x+2.5,p.y-2.5);g.moveTo(p.x-2.5,p.y+2.5);g.lineTo(p.x,p.y+5);g.lineTo(p.x+2.5,p.y+2.5);g.strokeStyle=on?'#14151a':col;g.lineWidth=1.3;g.stroke();
  if(on&&TL.T.lab){g.font='600 10px Inter,system-ui,sans-serif';g.textBaseline='middle';const w=g.measureText(TL.T.lab).width+8;g.fillStyle='rgba(14,15,20,.92)';g.fillRect(p.x+8,p.y-7,w,14);g.fillStyle='#fff';g.fillText(TL.T.lab,p.x+12,p.y)}
  g.restore()}
/* nothing before the song start: the lane's line and fill begin at beat 0 */
{const _d=paDrawLane;paDrawLane=function(g,w,top,vy,LI,col){const x0=X0+(0-V.x)*V.ppb;if(x0>=w)return;g.save();if(x0>X0){g.beginPath();g.rect(x0,top,w-x0,LH);g.clip()}
  try{_d.apply(this,arguments);if(LI&&LI.id)tlTrimDraw(g,top,vy,LI,LI.off?'#8a8d96':col)}catch(e){console.error('task TLA trim',e)}finally{g.restore()}}}
function tlTrimHit(x,y){if(x<X0)return null;const LA=laneAt(x,y);if(!LA||!LA.k.startsWith('p:')||LH<18)return null;const id=LA.k.slice(2),pts=(S.pauto||{})[id];if(!pts||!pts.length)return null;
  const p=tlTrimPos(LA.top,v=>LA.top+3+(1-v)*(LH-6),pts);if(p.x<X0+4)return null;return Math.abs(x-p.x)<=7&&Math.abs(y-p.y)<=10?{id,LA,pts}:null}
addEventListener('pointerdown',e=>{if(e.button!==0||e.target!==arr)return;const{x,y}=arrPt(e),H=tlTrimHit(x,y);if(!H)return;e.preventDefault();e.stopImmediatePropagation();
  pushUndo();try{arr.setPointerCapture(e.pointerId)}catch(err){}const o=H.pts.map(q=>q.v),m=(Math.min(...o)+Math.max(...o))/2;TL.T={id:H.id,pts:H.pts,o,m,y0:y,t:H.LA.t,lab:'0%'};dirty=true},true);
addEventListener('pointermove',e=>{const T=TL.T;if(!T){if(e.target===arr&&!e.buttons){const{x,y}=arrPt(e);if(tlTrimHit(x,y))arr.style.cursor='ns-resize'}return}
  const{y}=arrPt(e),dv=-(y-T.y0)/Math.max(1,LH-6);
  if(e.shiftKey){const k=Math.max(0,1+dv*2);T.pts.forEach((q,i)=>{q.v=clamp(T.m+(T.o[i]-T.m)*k,0,1)});T.lab='×'+k.toFixed(2)}
  else{T.pts.forEach((q,i)=>{q.v=clamp(T.o[i]+dv,0,1)});T.lab=(dv>=0?'+':'')+Math.round(dv*100)+'%'}
  dirty=true;try{uvATouch('p:'+T.id,T.t)}catch(err){}try{paPrev(T.id,envAt(T.pts,curDisp(),.5))}catch(err){}},true);
addEventListener('pointerup',()=>{if(!TL.T)return;const T=TL.T;TL.T=null;dirty=true;try{uvATouch('p:'+T.id,T.t)}catch(e){}changed(false)},true);
/* ===== end of task TLA ===== */
