/* ===== task TLA (10 Dec 2026, Ilja): Touch / Latch automation recording with glide back, segment shapes menu, trim handle ===== */
/* record modes (UI.autoMode): 'write' = as before (writes while a control moves), 'touch' = writes while the hand is on the control
   (mouse held, a Push 1 knob touched, or a MIDI knob still turning in the last 0.4 s), then glides back to the old line over UI.autoGlide ms;
   'latch' = from the first move it keeps writing the last value until playback stops. Right-click the record button to pick. */
var TL={ep:new Map(),a:new Map(),ptr:false,in:0,T:null,sel:new Set(),G:null,es:new Set()};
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
  pts.push({b:b+G,v:tv});pts.sort((x,z)=>x.b-z.b);dirty=true;try{const t=paOwner(id);uvATouch(LK,t)}catch(e){}}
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
function tlSeg(x,y){if(x<X0)return null;const LA=laneAt(x,y);if(!LA||LA.k==='+'||LA.k.startsWith('tk:'))return null;
  if(!LA.k.startsWith('p:')){const b=V.x+(x-X0)/V.ppb,c=laneClip(LA.t,b),pts=c&&c.env&&c.env[LA.k];if(!pts||pts.length<2)return null;const lb=b-c.start,i=pts.findIndex(q=>q.b>lb);if(i<1)return null;return{id:null,LA,pts,a:pts[i-1],z:pts[i],c}}
  const id=LA.k.slice(2),pts=(S.pauto||{})[id]||[];if(pts.length<2)return null;
  const b=V.x+(x-X0)/V.ppb;let i=pts.findIndex(q=>q.b>b);if(i<1)return null;return{id,LA,pts,a:pts[i-1],z:pts[i]}}
function tlShapeMenu(cx,cy,G){const{id,pts,a}=G,SS=id?(uvAInSel(id)&&PSEL.set.has(a)?PSEL.set:null):(TL.sel.has(a)?TL.sel:null),sel=SS?[...SS].filter(q=>q!==pts[pts.length-1]&&pts.includes(q)):[a],cur=a.s||'',t=id?paOwner(id):G.LA.t,LK=id?'p:'+id:G.LA.k,orig=new Map(sel.map(q=>[q,{s:q.s,c:q.c}]));let pv=false;
  const touch=()=>{dirty=true;try{uvATouch(LK,t)}catch(e){}},ap=k=>{for(const q of sel){if(k){if(q.s!==k)q.c=0;q.s=k}else{delete q.s;q.c=0}}};
  /* hover = live preview, nothing committed: the shapes are put back when the pointer leaves, another item is hovered or the menu closes (Ilja, 11 Dec) */
  const restore=()=>{if(!pv)return;pv=false;for(const[q,o]of orig){if(o.s===undefined)delete q.s;else q.s=o.s;if(o.c===undefined)delete q.c;else q.c=o.c}touch()};
  const prev=k=>{restore();if(k===undefined)return;ap(k);pv=true;touch()};
  const put=k=>{restore();pushUndo();ap(k);touch();changed(false)};
  const more=d=>{restore();pushUndo();for(const q of sel)if(q.s)q.c=Math.round(clamp((+q.c||0)+d*(q.s==='st'?1/3:q.s==='sc'?.2:2/7),-1,1)*1000)/1000;touch();changed(false)};
  /* open the Automation editor on exactly these dots: the playhead goes to the first one and the range is the selection (first dot to the dot after the last) */
  const edit=()=>{restore();const off=G.c?G.c.start:0,ix=sel.map(q=>pts.indexOf(q)).filter(i=>i>=0).sort((x,y)=>x-y);if(!ix.length)return;const lo=off+pts[ix[0]].b,hi=off+pts[Math.min(pts.length-1,ix[ix.length-1]+1)].b;
    if(typeof play!=='undefined'&&play.on)stop();pos=Math.max(0,lo);dirty=true;if(id)asmMake(t,id,null,null,cx,cy);else asmMake(t,null,G.c,G.LA.k,cx,cy);const W=ASM.w;if(W){W.fit={a:lo,b:Math.max(lo+1e-3,hi)};W.rk='fit';asmRender()}};
  const it=[{head:sel.length>1?'Shape of '+sel.length+' segments':'Segment shape'},{label:'Curve',check:!cur,sub:'A straight or bent line (drag the diamond to bend it).',hov:'',act:()=>put('')}];
  for(const k of Object.keys(TLSH))it.push({label:TLSH[k],check:cur===k,hov:k,act:()=>put(k)});
  if(cur){const w=cur==='st'?'steps':cur==='sc'?'steep':cur==='h'?'':'waves';if(w)it.push('-',{label:cur==='sc'?'Steeper':'More '+w,act:()=>more(1)},{label:cur==='sc'?'Softer':'Fewer '+w,act:()=>more(-1)})}
  it.push('-',{label:'Open editor',sub:'Open the Automation editor on exactly these dots.',act:edit});it.tlPrev=prev;it.tlEnd=restore;
  openMenu(cx,cy,it)}
{const hv=e=>{const M=MENU;if(!M||!M.tlPrev)return;const b=e.target.closest&&e.target.closest('button[data-i]'),i=b&&M[+b.dataset.i];M.tlPrev(i&&i.hov!==undefined?i.hov:undefined)};
 ctxm.addEventListener('pointerover',hv);ctxm.addEventListener('focusin',hv);ctxm.addEventListener('pointerleave',()=>{if(MENU&&MENU.tlPrev)MENU.tlPrev(undefined)});
 const end=e=>{if(MENU&&MENU.tlEnd&&(!e||!e.target||!e.target.closest||!e.target.closest('#ctxm')))MENU.tlEnd()};document.addEventListener('pointerdown',end,true);addEventListener('blur',()=>end());addEventListener('keydown',e=>{if(e.key==='Escape'&&MENU&&MENU.tlEnd)MENU.tlEnd()},true)}
{const _r=asmRanges;asmRanges=function(W){const o=_r.apply(this,arguments);if(W&&W.fit)o.unshift({k:'fit',n:'Selected dots',a:W.fit.a,b:W.fit.b});return o}}
addEventListener('contextmenu',e=>{if(e.target!==arr||(RS&&!RS.fake)||performance.now()-RSEND<450)return;const{x,y}=arrPt(e);const G=tlSeg(x,y);if(!G)return;if(G.id){const H=paHit(x,y);if(!H||H.i>=0)return}else if(tlDotAt(x,y))return;
  e.preventDefault();e.stopImmediatePropagation();tlShapeMenu(e.clientX,e.clientY,G)},true);

/* trim (Ilja, 10 Dec): a small handle just LEFT of each automation's first dot, outside the line, in the lane's colour, joined to the
   first dot by a short stub. Every parameter lane and every clip's envelope has one. Drag it up or down and the whole line moves
   (Shift: stretch from its middle). One undo step per drag. Handles sit at song positions, never screen positions: the arrangement's
   tile cache copies by song position (v1.061 ghosted). Before the song start a handle may sit in the empty space. */
/* every handle of lane j of track t (top = lane top on screen): parameter lane = one, clip envelope lane = one per clip with dots */
/* size and visibility follow the dots (lfAutoDot): smaller zoomed out, a bit larger zoomed in, gone when the dots fade out */
function tlHK(){const D=lfAutoDot();return{k:clamp(D.r/2.6,.6,1.5),a:D.a}}
/* while a dot of that automation is being dragged or drawn, its handle stays where it was (Ilja, 11 Dec: it rode along with a dot drawn
   at the start, which looked like the trim moving only that dot) */
TL.fz=new Map();
/* non-destructive trim (Ilja, 11 Dec): the first drag on an automation keeps a record R = {o: the original heights, b: dot times, m: their
   middle, k: stretch, d: offset} next to it (S.pautoTrim[id] / clip.envTrim[k]); the dots shown are clamp(m+(o-m)*k+d). Dragging on picks the
   record up again while the dots still match it, so a line pushed flat comes back when dragged up. Any other edit of the dots drops it. */
function tlRecGet(H){const st=H.id?(S.pautoTrim=S.pautoTrim||{}):(H.c.envTrim=H.c.envTrim||{}),key=H.id||H.k,P=H.pts;let R=st[key];
  if(R&&R.o.length===P.length&&R.b.length===P.length){let ok=true;for(let i=0;i<P.length;i++)if(Math.abs(R.b[i]-P[i].b)>1e-9||Math.abs(P[i].v-clamp(R.m+(R.o[i]-R.m)*R.k+R.d,0,1))>1e-6){ok=false;break}if(ok)return{R,st,key}}
  const o=P.map(q=>q.v);R=st[key]={o,b:P.map(q=>q.b),m:(Math.min(...o)+Math.max(...o))/2,k:1,d:0};return{R,st,key}}
/* the handle sits at the first dot's time and at the middle of the automation's own height (halfway between its lowest and highest dot,
   Ilja 11 Dec), so a drag moves everything around its centre. One pass over the dots, the same work the line drawing already does. */
function tlMid(pts){let lo=1,hi=0;for(const q of pts){if(q.v<lo)lo=q.v;if(q.v>hi)hi=q.v}return(lo+hi)/2}
function tlAnchor(key,pts,busy){if(!busy){const a={b:pts[0].b,v:tlMid(pts)};TL.fz.set(key,a);return a}return TL.fz.get(key)||{b:pts[0].b,v:tlMid(pts)}}
/* dots picked with a right-click (Ilja, 11 Dec): on parameter lanes the existing selection (PSEL, also right-drag boxes), on clip envelope lanes TL.sel.
   With dots selected the handle belongs to them: it sits at their middle and moves only them. */
function tlSelOf(pts,id){const r=[];if(id){if(uvAInSel(id)&&PSEL.set.size)for(const q of pts)if(PSEL.set.has(q))r.push(q)}else if(TL.sel.size)for(const q of pts)if(TL.sel.has(q))r.push(q);return r}
function tlLaneHs(t,k,top,w){const out=[],K=tlHK().k,dx=4.5*K+4.5,vy=v=>top+3+tlD(k)+(1-v)*(LH-6-tlD(k)),Y=v=>clamp(vy(v),top+8,top+LH-8),A0=typeof ad!=='undefined'&&ad&&ad.k==='lpt'&&ad.LA&&ad.LA.k===k?ad.c:null;
  if(k.startsWith('p:')){const id=k.slice(2),pts=(S.pauto||{})[id];if(pts&&pts.length){const sl=tlSelOf(pts,id),pp=sl.length?sl:pts,a=tlAnchor(k+(sl.length?'#s':''),pp,!!(PD&&PD.id===id)||!!(TL.T&&TL.T.hkey===k)),x=X0+(a.b-V.x)*V.ppb;out.push({t,k,id,key:k,sel:!!sl.length,pts:pp,x:x-dx,fx:x,y:Y(a.v),fy:vy(envAt(pts,a.b,a.v)),off:aqoOff(id)})}}
  else for(const c of t.clips||[]){const pts=c.env&&c.env[k];if(!pts||!pts.length)continue;const x0=X0+(c.start-V.x)*V.ppb;if(x0+c.len*V.ppb<X0-300||x0>w+300)continue;const sl=tlSelOf(pts,null),pp=sl.length?sl:pts,a=tlAnchor(c.id+'|'+k+(sl.length?'#s':''),pp,A0===c||!!(TL.T&&TL.T.hkey===c.id+'|'+k)),x=x0+a.b*V.ppb;const B=tlBox(c,k);out.push({t,k,c,key:c.id+'|'+k,sel:!!sl.length,bx0:x0+B.s*V.ppb,bx1:x0+B.e*V.ppb,pts:pp,x:x-dx,fx:x,y:Y(a.v),fy:vy(envAt(pts,a.b,a.v)),off:!!(c.envOff&&c.envOff[k])})}
  tlPlace(out,k,top,w,K,dx);return out}
/* placement (Ilja, 11 Dec): each handle goes as near the middle of its automation as it can without covering a dot, a bend handle or
   another handle. Tried in order: just left of the first dot, one handle-width further left, then inside it stepping right; at each place from the middle outwards (up, down, up ...). Only the dots near the spot are looked at (binary search by time). */
function tlSrcs(H0,t,k){if(H0.id)return[{pts:(S.pauto||{})[H0.id]||H0.pts,off:0}];const r=[];for(const c of t.clips||[]){const p=c.env&&c.env[k];if(p&&p.length)r.push({pts:p,off:c.start})}return r}
function tlHit(cx,cy,hw,hh,srcs,pad,rd,bd,bend){for(const S0 of srcs){const P=S0.pts,bl=(cx-hw-pad-X0)/V.ppb+V.x-S0.off,br=(cx+hw+pad-X0)/V.ppb+V.x-S0.off;let lo=0,hi=P.length;while(lo<hi){const m=(lo+hi)>>1;if(P[m].b<bl)lo=m+1;else hi=m}
    for(let i=Math.max(0,lo-1);i<P.length;i++){const q=P[i];if(i>0&&P[i-1].b>br)break;
      if(rd>0){const px=X0+(S0.off+q.b-V.x)*V.ppb,py=S0.vy(q.v),ex=Math.max(Math.abs(px-cx)-hw,0),ey=Math.max(Math.abs(py-cy)-hh,0);if(ex*ex+ey*ey<rd*rd)return true}
      if(bend&&i>0){const a=P[i-1];if((q.b-a.b)*V.ppb>=30){const px=X0+(S0.off+(a.b+q.b)/2-V.x)*V.ppb,py=S0.vy(a.v+(q.v-a.v)*tlF(.5,a)),ex=Math.max(Math.abs(px-cx)-hw,0),ey=Math.max(Math.abs(py-cy)-hh,0);if(ex*ex+ey*ey<bd*bd)return true}}}}
  return false}
function tlPlace(out,k,top,w,K,dx){if(out.length===0)return;const D=lfAutoDot(),vy=v=>top+3+tlD(k)+(1-v)*(LH-6-tlD(k)),srcs=tlSrcs(out[0],out[0].t,k);for(const S0 of srcs)S0.vy=vy;
  const hw=4.5*K+2,hh=8*K+2,rd=D.a>0?D.r+2:0,bend=V.ppb>=10,yl=top+hh+1+(k.startsWith('p:')?0:TLBH+1),yh=top+LH-hh-1,st=Math.max(4,5*K),placed=[],lb=k.startsWith('p:')?X0+(0-V.x)*V.ppb:-1e9;/* placement depends on song positions only, never on the screen edge: a screen-pinned handle ghosted while scrolling (Ilja, 11 Dec) */
  out.sort((a,b)=>a.fx-b.fx);
  for(const H of out){const xs=[H.fx-dx,H.fx-dx-(2*hw+3)],ym=clamp(H.y,yl,yh);let best=null;for(let n=0;n<26;n++)xs.push(H.fx+dx+1+n*6);/* then inside the automation, stepping right until there is room between two dots */
    for(let pass=0;pass<2&&!best;pass++){const r2=pass?Math.max(0,rd*.55):rd,b2=pass?3:6;/* second pass: tighter margins when the line is dense */
      for(const cx of xs){if(cx-hw<lb||cx-hw<(H.bx0??-1e9)||cx+hw>(H.bx1??1e9))continue;/* always inside its own block (Ilja, 11 Dec) */
        for(let n=0;n<=2*Math.ceil((yh-yl)/st)&&!best;n++){const cy=ym+(n&1?1:-1)*Math.ceil(n/2)*st;if(cy<yl||cy>yh)continue;
          if(tlHit(cx,cy,hw,hh,srcs,8,r2,b2,bend))continue;if(placed.some(r=>Math.abs(r.x-cx)<2*hw+2&&Math.abs(r.y-cy)<2*hh+1))continue;best={x:cx,y:cy}}
        if(best)break}}
    if(best){H.x=best.x;H.y=best.y}if(!best&&H.bx0!==undefined&&H.bx1-H.bx0>=2*hw){H.x=clamp(H.x,H.bx0+hw,H.bx1-hw)}/* nowhere free: at least keep it in view */placed.push({x:H.x,y:H.y});
    if(TL.T&&TL.T.hkey===H.key){H.x=TL.T.hx;H.y=clamp(TL.T.hy+(TL.T.dy||0),top+8,top+LH-8)}}}
function tlEachLane(h,f){for(let i=0;i<S.tracks.length;i++){const t=S.tracks[i];if(!t.lanes||!t.lanes.length||HIDT.has(t))continue;t.lanes.forEach((k,j)=>{const top=AY+TRY[i]+V.th+j*LH-V.y;if(top>h||top+LH<AY)return;f(t,k,top)})}}
/* handles only show while the pointer is over their clip (or lane, or the handle itself): TL.hv holds that one key (Ilja, 11 Dec) */
function tlHv(x,y){if(x<X0)return null;const LA=laneAt(x,y);if(!LA)return null;const b=V.x+(x-X0)/V.ppb,Hs=tlLaneHs(LA.t,LA.k,LA.top,1e9);if(LA.k.startsWith('p:'))return Hs.length?Hs[0].key:null;
  const c=laneClip(LA.t,b);if(c)for(const H of Hs)if(H.c===c)return H.key;for(const H of Hs)if(Math.abs(x-H.x)<=14&&Math.abs(y-H.y)<=20)return H.key;return null}
function tlHvSet(key,t,k){if(TL.hv===key)return;const o=TL.hvL;TL.hv=key;TL.hvL=t?{t,k}:null;dirty=true;try{if(o)uvATouch(o.k,o.t);if(t)uvATouch(k,t)}catch(e){}}
function tlHDraw(g,H,col){const on=TL.T&&TL.T.hkey===H.key,x=H.x,y=H.y,Z=tlHK(),K=Z.k;if(Z.a<=0&&!on)return;if(!on&&TL.hv!==H.key)return;g.save();g.globalAlpha=on?1:Z.a;
  /* no stub line to the first dot (Ilja, 11 Dec): only the handle */g.translate(x,y);g.scale(K,K);
  g.beginPath();g.roundRect?g.roundRect(-4.5,-8,9,16,4):g.rect(-4.5,-8,9,16);g.fillStyle=on?col:col+'33';g.fill();g.strokeStyle=col;g.lineWidth=1.2;g.stroke();
  g.beginPath();g.moveTo(-2.2,-2.5);g.lineTo(0,-4.8);g.lineTo(2.2,-2.5);g.moveTo(-2.2,2.5);g.lineTo(0,4.8);g.lineTo(2.2,2.5);g.strokeStyle=on?'#14151a':col;g.lineWidth=1.3;g.stroke();g.scale(1/K,1/K);g.translate(-x,-y);
  if(on&&TL.T.lab){g.font='600 10px Inter,system-ui,sans-serif';g.textBaseline='middle';const tw=g.measureText(TL.T.lab).width+8;g.fillStyle='rgba(14,15,20,.92)';g.fillRect(x-tw-8,y-7,tw,14);g.fillStyle='#fff';g.fillText(TL.T.lab,x-tw-4,y)}g.restore()}
/* nothing before the song start on parameter lanes: the line and fill begin at beat 0 */
{const _d=paDrawLane;paDrawLane=function(g,w,top,vy,LI,col){const x0=X0+(0-V.x)*V.ppb;if(x0>=w)return;g.save();if(x0>X0){g.beginPath();g.rect(x0,top,w-x0,LH);g.clip()}
  try{_d.apply(this,arguments)}finally{g.restore()}}}
/* after the lanes: the move grip on top of each clip envelope, then every trim handle (on top, so the clip clip-rects never cut them) */
{const _d=drawLanes;drawLanes=function(g,w,h){_d.apply(this,arguments);if(LH<18)return;try{tlEachLane(h,(t,k,top)=>{const col0=dsAutoCol(k);g.save();g.beginPath();g.rect(X0,top,w-X0,LH);g.clip();
    if(!k.startsWith('p:'))for(const c of tlDraw(t,k)){const pts=c.env&&c.env[k];if(!pts||!pts.length)continue;const sp=tlSpan(c,k),x0=Math.max(X0,X0+(c.start+sp.s-V.x)*V.ppb),x1=Math.min(w,X0+(c.start+sp.e-V.x)*V.ppb);if(x1<=x0)continue;
      const mv=!!(TL.E&&TL.E.hit&&TL.E.hit.has(c.real||c)&&TL.E.k===k);const cc=c.envOff&&c.envOff[k]?'#8a8d96':col0;const es=TL.es.has(c.id+'|'+k)&&(c.pi===undefined||!TL.ep.has(c.id+'|'+k)||TL.ep.get(c.id+'|'+k)===c.pi);g.fillStyle=cc+(mv||es?'cc':'40');g.fillRect(x0,top+1,x1-x0,TLBH);g.fillStyle=cc;g.fillRect(x0,top+TLBH,x1-x0,1);/* a hairline box around every envelope block (Ilja, 11 Dec): its start and end read from the outline, no thick lines */g.save();g.strokeStyle=cc;g.globalAlpha=.5;g.lineWidth=1;g.strokeRect(x0+.5,top+.5,Math.max(1,x1-x0-1),LH-1);g.restore();
      let tx=4;if(es){/* selected (Ilja, 11 Dec): a thin outline in the lane's own colour (lightened only as much as the dark lane needs) and a tab at each end to resize the window */const sc=tlSelCol(cc),rl=X0+(c.start+sp.s-V.x)*V.ppb,rr=X0+(c.start+sp.e-V.x)*V.ppb,ed=tlEdgeOk(c.real||c,k)&&rr-rl>22;g.strokeStyle=sc;g.lineWidth=1;g.strokeRect(x0+.5,top+.5,Math.max(1,x1-x0-1),LH-1);
        if(ed){g.fillStyle=sc;const tab=(xx)=>{g.beginPath();g.roundRect?g.roundRect(xx,top,TLTW,TLBH+1,[3,3,0,0]):g.rect(xx,top,TLTW,TLBH+1);g.fill();g.fillStyle='rgba(20,21,26,.7)';g.fillRect(xx+2,top+3,1,TLBH-5);g.fillRect(xx+TLTW-3,top+3,1,TLBH-5);g.fillStyle=sc};if(rl>=X0){tab(rl);tx=TLTW+3}if(rr<=w)tab(rr-TLTW)}}
      if(x1-x0>30){g.save();g.beginPath();g.rect(x0,top,x1-x0,TLBH+1);g.clip();g.font='500 8px Inter,system-ui,sans-serif';g.textBaseline='middle';g.fillStyle=mv?'#14151a':'rgba(255,255,255,.85)';g.fillText(ENVNAME[k]||k,x0+tx,top+1+TLBH/2);g.restore()}
      {const ix=tlIconX(c,k,sp,w);if(ix!==null){g.save();g.strokeStyle=mv?'#14151a':'rgba(255,255,255,.9)';g.lineWidth=1.2;g.beginPath();g.moveTo(ix,top+8);g.lineTo(ix+3,top+3.5);g.lineTo(ix+6,top+6.5);g.lineTo(ix+9,top+2.5);g.stroke();g.restore()}}}
    if(TL.sel.size&&!k.startsWith('p:')){const D=tlD(k);g.strokeStyle='#fff';g.lineWidth=1.4;for(const c of t.clips||[]){const P=c.env&&c.env[k];if(!P)continue;const x0=X0+(c.start-V.x)*V.ppb;for(const q of P)if(TL.sel.has(q)){g.beginPath();g.arc(x0+q.b*V.ppb,top+3+D+(1-q.v)*(LH-6-D),lfAutoDot().r+2.2,0,7);g.stroke()}}}
    for(const H of tlLaneHs(t,k,top,w))tlHDraw(g,H,H.off?'#8a8d96':col0);g.restore()});tlGhost(g,w)}catch(e){console.error('task TLA handles',e)}}}
/* a hidden handle cannot be grabbed (the dots still can) */
/* grabbable whenever it can be seen, with a hit area a little larger than the drawn tab (never under 12 x 18 px) */
function tlTrimHit(x,y){const Z=tlHK();if(x<X0||LH<18||Z.a<.15)return null;const LA=laneAt(x,y);if(!LA)return null;for(const H of tlLaneHs(LA.t,LA.k,LA.top,1e9))if(H.key===TL.hv&&Math.abs(x-H.x)<=Math.max(6,4.5*Z.k+2.5)&&Math.abs(y-H.y)<=Math.max(9,8*Z.k+2.5))return H;return null}
/* the move grip: the top 6 px of a clip's envelope (like a clip's title), not on a dot */
/* the move bar on top of each clip envelope: 10 px, with the envelope's name (Ilja, 10 Dec) */
var TLBH=10,TLTW=8;
function tlSelCol(c){const m=/^#([0-9a-f]{6})$/i.exec(c||'');if(!m)return'#fff';const n=parseInt(m[1],16),r=n>>16,g=n>>8&255,b=n&255,l=(.299*r+.587*g+.114*b)/255,f=l<.35?.6:l<.6?.3:.12,mx=v=>Math.round(v+(255-v)*f);return'#'+[mx(r),mx(g),mx(b)].map(v=>v.toString(16).padStart(2,'0')).join('')}
/* the window tabs work on a block that is its own envelope (no cover pieces cut into it) */
/* a small envelope icon at the top right of every envelope (Ilja, 11 Dec): click = open the Automation editor on this envelope */
function tlIconX(c,k,sp,w){const rl=X0+(c.start+sp.s-V.x)*V.ppb,rr=Math.min(X0+(c.start+sp.e-V.x)*V.ppb,w),x=rr-TLTW-15;return rr-rl>=60&&x>=X0&&x>rl+40?x:null}
function tlIconHit(x,y){if(x<X0||LH<18)return null;const LA=laneAt(x,y);if(!LA||LA.k.startsWith('p:')||y-LA.top>TLBH+1||y-LA.top<0)return null;
  for(const c of[...tlDraw(LA.t,LA.k)].reverse()){const P=c.env&&c.env[LA.k];if(!P||!P.length)continue;const ix=tlIconX(c,LA.k,tlSpan(c,LA.k),1e9);if(ix!==null&&x>=ix-3&&x<=ix+12)return{LA,c:c.real||c,k:LA.k}}return null}
function tlEdgeOk(c,k){return!tlCovGet(c,k).some(x=>x.by===c.id)}
function tlEdgeHit(x,y){if(x<X0||LH<18||!TL.es.size)return null;const LA=laneAt(x,y);if(!LA||LA.k.startsWith('p:')||y-LA.top>TLBH+1||y-LA.top<0)return null;
  for(const c of LA.t.clips||[]){if(!TL.es.has(c.id+'|'+LA.k)||!c.env||!c.env[LA.k]||!c.env[LA.k].length||!tlEdgeOk(c,LA.k))continue;const sp=tlBox(c,LA.k),xl=X0+(c.start+sp.s-V.x)*V.ppb,xr=X0+(c.start+sp.e-V.x)*V.ppb;if(xr-xl<=22)continue;
    if(xl>=X0&&x>=xl-1&&x<=xl+TLTW)return{LA,c,k:LA.k,side:'s',sp};if(x>=xr-TLTW&&x<=xr+1)return{LA,c,k:LA.k,side:'e',sp}}return null}
/* resize the window: plain = the dots stay where they are (those outside are cut, an edge dot keeps the line's value there; growing adds nothing, the last value is held),
   Alt = the dots stretch with the edge. Snaps to the global grid, Shift = free. Every move starts again from the copy taken at pointer down. */
function tlEdgeStep(at){const m=gsnCur();if(m==='off')return 0;if(m==='auto')return Math.min(4,uvGridStep());if(GSN.bars[m])return Math.min(barPos(Math.max(0,at||0)).len,uvGridStep());return GSN.q[m]||1}
/* non-destructive (Ilja, 11 Dec): what the window cuts away is kept in c.envFull[k] = {full: all dots, sig: the dots as the cut left them}; while the dots are untouched the next resize starts again from the full list,
   so dragging the edge back out brings them back. Any other edit of the dots makes the record stale and it is dropped. Free in length (not tied to the clip), only the grid snaps. */
function tlEdgeBase(c,k){const F=c.envFull&&c.envFull[k];return F&&F.sig===JSON.stringify(c.env[k])?F.full.map(q=>({...q})):c.env[k].map(q=>({...q}))}
function tlEdgeMove(x,e){const W=TL.W,c=W.c,k=W.k,mw=.25,abs0=c.start+(W.side==='s'?W.s0:W.e0),raw=abs0+(x-W.x0)/V.ppb,st=e.shiftKey?0:tlEdgeStep(raw),tg=(st?Math.round(raw/st)*st:raw)-c.start;
  let ns=W.s0,ne=W.e0;if(W.side==='s')ns=Math.min(tg,W.e0-mw);else ne=Math.max(tg,W.s0+mw);
  let L;if(e.altKey){const f=(ne-ns)/Math.max(1e-6,W.e0-W.s0);L=W.cur.map(q=>({...q,b:Math.round((ns+(q.b-W.s0)*f)*1e6)/1e6}));W.stash=null}
  else{const def=ENVDEF[k],E=1e-6,B=W.p0;L=B.filter(q=>q.b>=ns-E&&q.b<=ne+E).map(q=>({...q}));if(B.some(q=>q.b<ns-E)&&(!L.length||L[0].b>ns+E))L.unshift({b:ns,v:envAt(B,ns,def)});if(B.some(q=>q.b>ne+E)&&(!L.length||L[L.length-1].b<ne-E))L.push({b:ne,v:envAt(B,ne,def)});if(!L.length)L.push({b:ns,v:envAt(B,ns,def)},{b:ne,v:envAt(B,ne,def)});
    W.stash=B.some(q=>q.b<ns-E||q.b>ne+E)?{full:B.map(q=>({...q}))}:null}
  c.env[k]=L;tlSetBox(c,k,{s:ns,e:ne});dirty=true;try{uvATouch(k,W.t)}catch(er){}}
const TLICON='Open the Automation editor on this envelope.',TLEDGE='Tab: drag to make this envelope\'s window smaller or larger; the automation inside stays where it is (what is outside is cut). Alt-drag stretches the automation with the edge. Shift = no snap.';
/* the clips of a lane as drawn: a clip whose lane holds covered/split blocks shows one stand-in per block (own dots, box, bar, line) */
function tlDraw(t,k){const r=[];for(const c of t.clips||[]){const pc=c.envCov&&c.envCov[k]?tlPieces(c,k):null;if(!pc){r.push(c);continue}pc.forEach((g,i)=>r.push(Object.assign(Object.create(c),{env:{[k]:g.pts},envBox:{[k]:{s:g.s,e:g.e}},real:c,pi:i})))}return r}
/* an envelope's block (Ilja, 11 Dec): from its first to its last dot; the bar you grab and move as one box. */
function tlSpan(c,k){return tlBox(c,k)}
function tlSetSpan(c,k,B){tlSetBox(c,k,B)}
const TLGRIP='Envelope: click to select (Shift adds), drag to move it, or all selected ones together (Shift: no snap, Alt: copy). Cmd/Ctrl-drag slides only the automation inside its clip. Delete removes the selected envelopes.';
function tlGripHit(x,y){if(x<X0||LH<18)return null;const LA=laneAt(x,y);if(!LA||LA.k.startsWith('p:')||y-LA.top>TLBH+1||y-LA.top<0)return null;const b=V.x+(x-X0)/V.ppb;
  for(const c of[...(LA.t.clips||[])].reverse()){/* the one drawn on top (the last) wins where blocks overlap */const pts=c.env&&c.env[LA.k];if(!pts||!pts.length)continue;const sp=tlBox(c,LA.k);if(b<c.start+sp.s-1e-6||b>c.start+sp.e+1e-6)continue;
    const x0=X0+(c.start-V.x)*V.ppb;if(pts.some(q=>Math.hypot(x0+q.b*V.ppb-x,LA.top+3+tlD(LA.k)+(1-q.v)*(LH-6-tlD(LA.k))-y)<5))return null;return{LA,c,k:LA.k,pts,b,sp}}return null}
/* outside an automation (Ilja, 11 Dec): more than 24 px left of a parameter lane's first dot, or on a clip-envelope lane away from any clip,
   the lane acts like the background: the hand, and dragging moves the view. Close to the automation's edge the pen still draws. */
function tlOut(x,y){if(x<X0)return false;const LA=laneAt(x,y);if(!LA)return false;
  if(LA.k.startsWith('p:')){const pts=(S.pauto||{})[LA.k.slice(2)];return!!(pts&&pts.length&&x<X0+(pts[0].b-V.x)*V.ppb-24)}
  const b=V.x+(x-X0)/V.ppb;if(laneClip(LA.t,b))return false;if((LA.t.clips||[]).some(c=>{const B=c.env&&c.env[LA.k]&&c.env[LA.k].length?tlBox(c,LA.k):null;return B&&b>=c.start+B.s-.5&&b<=c.start+B.e+.5}))return false;return!(LA.t.clips||[]).some(c=>Math.abs(X0+(c.start-V.x)*V.ppb-x)<24||Math.abs(X0+(c.start+c.len-V.x)*V.ppb-x)<24)}
addEventListener('pointerdown',e=>{if(e.button!==0||e.target!==arr||typeof ad==='undefined'||ad)return;const{x,y}=arrPt(e);if(tlTrimHit(x,y)||!tlOut(x,y))return;
  e.preventDefault();e.stopImmediatePropagation();if(SELR||SELCS.size)selClear();arr.setPointerCapture(e.pointerId);ad={k:'pan',x0:x,y0:y,vx:V.x,vy:V.y};arr.style.cursor='grabbing';TL.cur='';dirty=true},true);
addEventListener('pointerdown',e=>{if(e.button!==0||e.target!==arr)return;const{x,y}=arrPt(e),H=tlTrimHit(x,y);
  if(H){e.preventDefault();e.stopImmediatePropagation();pushUndo();try{arr.setPointerCapture(e.pointerId)}catch(err){}let rc;if(H.sel){const o=H.pts.map(q=>q.v);rc={R:{o,b:H.pts.map(q=>q.b),m:(Math.min(...o)+Math.max(...o))/2,k:1,d:0},st:{},key:'s'}}else rc=tlRecGet(H);TL.T={id:H.id,k:H.k,pts:H.pts,hkey:H.key,rc,d0:rc.R.d,k0:rc.R.k,y0:y,hx:H.x,hy:H.y,dy:0,t:H.t,lab:'0%'};arr.style.cursor='grabbing';TL.cur='grabbing';dirty=true;return}
  const IH=tlIconHit(x,y);if(IH){e.preventDefault();e.stopImmediatePropagation();try{asmOpenEnv(IH.LA.t,IH.c,IH.k)}catch(er){console.error('task TLA icon',er)}return}
  const EH=tlEdgeHit(x,y);if(EH){e.preventDefault();e.stopImmediatePropagation();pushUndo();try{arr.setPointerCapture(e.pointerId)}catch(err){}TL.W={c:EH.c,k:EH.k,t:EH.LA.t,side:EH.side,s0:EH.sp.s,e0:EH.sp.e,p0:tlEdgeBase(EH.c,EH.k),cur:EH.c.env[EH.k].map(q=>({...q})),oldF:EH.c.envFull&&EH.c.envFull[EH.k]?{...EH.c.envFull[EH.k]}:null,box0:EH.c.envBox&&EH.c.envBox[EH.k]?{...EH.c.envBox[EH.k]}:null,x0:x};arr.style.cursor='ew-resize';TL.cur='';return}
  const G=tlGripHit(x,y);if(!G)return;e.preventDefault();e.stopImmediatePropagation();pushUndo();try{arr.setPointerCapture(e.pointerId)}catch(err){}
  const pt=tlPart(G.c,G.k,G.b-G.c.start);TL.E={c:G.c,k:G.k,t:G.LA.t,B0:pt.B,pt,sn:tlSnap(G.k),key:G.c.id+'|'+G.k,mod:!!(e.shiftKey||e.metaKey||e.ctrlKey),was:TL.es.has(G.c.id+'|'+G.k),p0:pt.pts.map(q=>Object.assign({},q)),b0:G.b,x0:x,y0:y,oy:y-G.LA.top,go:false,touched:new Map(),hit:new Set(),n:0,ap:null,tmp:[]};/* selecting works like clips: a press selects (Shift/Cmd adds), a click on a selected one narrows or removes it, Delete removes all selected, a drag moves all selected together */
  {const E=TL.E;if(!E.was){if(!E.mod)TL.es=new Set();TL.es.add(E.key)}/* only the part under the pointer is selected, not the other envelope that overlaps it in the same clip */{const pc=tlPieces(G.c,G.k),lb=G.b-G.c.start;if(pc){const pi=pc.findIndex(g=>lb>=g.s-1e-6&&lb<=g.e+1e-6);if(pi>=0)TL.ep.set(E.key,pi);else TL.ep.delete(E.key)}else TL.ep.delete(E.key)}TL.sel=new Set();dirty=true}arr.style.cursor='grabbing';TL.cur=''},true);
/* clip envelope move (Ilja, 10 Dec): the envelope moves freely by any amount (snapped to the zoom's grid, Shift = free) and to any
   track; it stays its own parameter. Each dot lands in whichever clip of that track is under it (edge dots are added where a clip
   starts or ends), dots over a gap are left out. A ghost of the whole envelope follows the pointer at all times, so it never disappears.
   Every move starts again from the copies taken at pointer down. Alt copies. */
/* the Automation editor follows envelope moves (Ilja, 11 Dec): when an envelope of the lane it edits is lifted, dropped, moved with others or put back, its baseline is the lane as it is now and its graph is redrawn (nothing when no editor is open) */
function tlEdSync(k){const W=ASM.w;if(!W||!W.ec||W.ek!==k)return;asmFree();W.oe=new Map(S.tracks.flatMap(tt=>tt.clips).map(cc=>[cc.id,cc.env&&cc.env[k]?asmCl(cc.env[k]):null]));W.dirty=false;W.oc=null;try{asmPreview()}catch(e){}}
function tlUndoMove(E){const k=E.k;for(const m of E.sn){const c=m.c;if(m.env){(c.env=c.env||{})[k]=m.env.map(q=>Object.assign({},q))}else if(c.env)delete c.env[k];tlBoxSet(c,k,m.box);tlCovSet(c,k,m.cov?JSON.parse(JSON.stringify(m.cov)):[])};tlEdSync(k)}
/* FL Studio style (Ilja, 11 Dec): an envelope is one block (c.envBox[k] = {s,e}, clip-local beats, it may reach past the clip; default the whole clip)
   that moves whole: dots, held parts and bar together, to any position and any track. Nothing is cut: dots past the clip's edge are kept (they are
   only silent there). The landing is worked out on every move but written on drop (a move costs one cheap redraw, the ghost follows the pointer exactly).
   On the target track the block lands in the clip it overlaps most (else the nearest one); an envelope already there keeps its dots outside the block. */
function tlMultiInit(E){E.multi=[];for(const key of TL.es){const i=key.indexOf('|'),cid=key.slice(0,i),k=key.slice(i+1);for(const t of S.tracks)for(const c of t.clips||[])if(c.id===cid&&c.env&&c.env[k]&&c.env[k].length)E.multi.push({t,c,k,L:c.env[k].map(q=>Object.assign({},q)),B:tlBox(c,k),bx:c.envBox&&c.envBox[k]?Object.assign({},c.envBox[k]):null,cv:JSON.parse(JSON.stringify(tlCovGet(c,k)))})}}
function tlMultiUndo(E){for(const m of E.multi){m.c.env[m.k]=m.L.map(q=>Object.assign({},q));if(m.bx)(m.c.envBox=m.c.envBox||{})[m.k]=Object.assign({},m.bx);else if(m.c.envBox){delete m.c.envBox[m.k];if(!Object.keys(m.c.envBox).length)delete m.c.envBox}tlCovSet(m.c,m.k,JSON.parse(JSON.stringify(m.cv)))}}
/* several selected envelopes move together in time (each stays on its own clip and lane): live, from the copies taken at the first move */
function tlMultiMove(E,x,e){tlMultiUndo(E);const raw=V.x+(x-X0)/V.ppb-E.b0,free=!!(e&&(e.shiftKey||e.altKey)),db=gsnDelta(raw,free,E.b0)/* task GSN */;
  for(const m of E.multi){m.c.env[m.k]=m.L.map(q=>Object.assign({},q,{b:q.b+db}));tlSetBox(m.c,m.k,{s:m.B.s+db,e:m.B.e+db});tlCovSet(m.c,m.k,tlCovShift(m.cv,db));try{uvATouch(m.k,m.t)}catch(er){}}tlEdSync(E.k);dirty=true}
/* Covering is not deleting (Ilja, 11 Dec): one parameter cannot have two values at once, so a block dropped over another envelope of the same parameter plays instead of it,
   but nothing of the other is lost. c.envCov[k] = [{by, s, e, dots, ob, ed}] holds what a cover hides: its dots, its old block (ob, null = default) and the edge dot added where a
   neighbour was cut (ed). Grab the cover (its part of the bar) and move it away and the covered envelope returns exactly; grab the other part and that one lifts, the cover stays.
   Only on drop and lift is anything computed; drawing and playback read the plain dots and block as before. */
function tlCovGet(c,k){return c.envCov&&c.envCov[k]||[]}
function tlCovSet(c,k,L){if(L.length)(c.envCov=c.envCov||{})[k]=L;else if(c.envCov){delete c.envCov[k];if(!Object.keys(c.envCov).length)delete c.envCov}}
function tlBoxSet(c,k,b){if(b)(c.envBox=c.envBox||{})[k]=Object.assign({},b);else if(c.envBox){delete c.envBox[k];if(!Object.keys(c.envBox).length)delete c.envBox}}
function tlCovShift(L,d){return L.map(en=>({by:en.by,s:en.s+d,e:en.e+d,dots:en.dots.map(q=>Object.assign({},q,{b:q.b+d})),ob:en.ob?{s:en.ob.s+d,e:en.ob.e+d}:null,ed:en.ed?Object.assign({},en.ed,{b:en.ed.b+d}):null}))}
function tlSnap(k){const r=[];for(const t of S.tracks)for(const c of t.clips||[])if(c.env&&c.env[k]||c.envCov&&c.envCov[k])r.push({c,env:c.env&&c.env[k]?c.env[k].map(q=>Object.assign({},q)):null,box:c.envBox&&c.envBox[k]?Object.assign({},c.envBox[k]):null,cov:c.envCov&&c.envCov[k]?JSON.parse(JSON.stringify(c.envCov[k])):null});return r}
function tlInR(L,q){return L.some(en=>q.b>=en.s-1e-6&&q.b<=en.e+1e-6)}
/* which envelope is grabbed: the cover (dots inside its range), or the covered old one (dots outside plus the hidden ones), or a plain one */
function tlPart(c,k,bc){const P=c.env[k],L=tlCovGet(c,k).filter(en=>en.by===c.id),plain={mode:null,pts:P,B:tlBox(c,k)};if(!L.length)return plain;
  let hit=null;for(let i=L.length-1;i>=0;i--)if(bc>=L[i].s-1e-6&&bc<=L[i].e+1e-6){hit=L[i];break}
  if(hit){const pts=P.filter(q=>q.b>=hit.s-1e-6&&q.b<=hit.e+1e-6);return pts.length?{mode:'cov',en:hit,pts,B:{s:hit.s,e:hit.e}}:plain}
  const pts=[...P.filter(q=>!tlInR(L,q)),...L.flatMap(en=>en.dots)].sort((a,b)=>a.b-b.b);if(!pts.length)return plain;const ob=L[0].ob||{s:0,e:c.len};
  return{mode:'old',pts,B:{s:Math.min(ob.s,pts[0].b),e:Math.max(ob.e,pts[pts.length-1].b)}}}
function tlRestoreFor(cc,k){for(const t of S.tracks)for(const q of t.clips||[]){if(q===cc)continue;const L=tlCovGet(q,k);if(!L.some(en=>en.by===cc.id))continue;const keep=[];
  for(let i=L.length-1;i>=0;i--){const en=L[i];if(en.by!==cc.id){keep.unshift(en);continue}let P=(q.env&&q.env[k]||[]).filter(d=>!(en.ed&&Math.abs(d.b-en.ed.b)<1e-6));P=[...P,...en.dots.map(d=>Object.assign({},d))].sort((a,b)=>a.b-b.b);(q.env=q.env||{})[k]=P;tlBoxSet(q,k,en.ob)}
  tlCovSet(q,k,keep);try{uvATouch(k,t)}catch(er){}}}
function tlLiftApply(c,k,pt){const L=tlCovGet(c,k);
  if(pt&&pt.mode==='cov'){const en=pt.en;let P=c.env[k].filter(q=>!(q.b>=en.s-1e-6&&q.b<=en.e+1e-6));P=[...P,...en.dots.map(q=>Object.assign({},q))].sort((a,b)=>a.b-b.b);c.env[k]=P;tlBoxSet(c,k,en.ob);tlCovSet(c,k,L.filter(x=>x!==en));tlRestoreFor(c,k)}
  else if(pt&&pt.mode==='old'){const own=L.filter(x=>x.by===c.id);c.env[k]=c.env[k].filter(q=>tlInR(own,q));tlBoxSet(c,k,{s:Math.min(...own.map(x=>x.s)),e:Math.max(...own.map(x=>x.e))});tlCovSet(c,k,L.filter(x=>x.by!==c.id))}
  else{c.env[k]=[];tlBoxSet(c,k,null);tlRestoreFor(c,k)}}
function tlLift(c,k,pt){tlLiftApply(c,k,pt)}
/* on drop: envelopes of the same parameter in other clips of the track that the block overlaps lose that part from view (kept in their envCov); the larger side stays */
function tlCoverOthers(tt,tc,k,nb){const cs=tc.start+nb.s,ce=tc.start+nb.e;for(const q of tt.clips||[]){if(q===tc||!q.env||!q.env[k]||!q.env[k].length)continue;const B=tlBox(q,k);
    const lo=Math.max(B.s,cs-q.start),hi=Math.min(B.e,ce-q.start);if(hi-lo<=1e-6)continue;let h0,h1,nbx=null;
    if(lo<=B.s+1e-6&&hi>=B.e-1e-6){h0=B.s;h1=B.e}else if(lo<=B.s+1e-6){h0=B.s;h1=hi;nbx={s:hi,e:B.e}}else if(hi>=B.e-1e-6){h0=lo;h1=B.e;nbx={s:B.s,e:lo}}else if(lo-B.s>=B.e-hi){h0=lo;h1=B.e;nbx={s:B.s,e:lo}}else{h0=B.s;h1=hi;nbx={s:hi,e:B.e}}
    const P=q.env[k],dots=P.filter(d=>d.b>=h0-1e-6&&d.b<=h1+1e-6).map(d=>Object.assign({},d)),en={by:tc.id,s:h0,e:h1,dots,ob:q.envBox&&q.envBox[k]?Object.assign({},q.envBox[k]):null,ed:null};
    let np=P.filter(d=>!(d.b>=h0-1e-6&&d.b<=h1+1e-6));if(nbx){const cut=nbx.s>B.s+1e-6?nbx.e:nbx.s,edge=nbx.s>B.s+1e-6?nbx.s:nbx.e;/* the cut edge */
      const ce2=nbx.e===B.e&&nbx.s>B.s?nbx.s:nbx.e;void cut;void ce2;const eb=(nbx.s>B.s+1e-6)?nbx.s:nbx.e;void edge;if(!np.some(d=>Math.abs(d.b-eb)<1e-6)){en.ed={b:eb,v:envAt(P,eb,.5)};np.push(Object.assign({},en.ed))}np.sort((a,b)=>a.b-b.b)}
    if(nbx){q.env[k]=np;tlBoxSet(q,k,nbx)}else{delete q.env[k];tlBoxSet(q,k,null)}tlCovSet(q,k,[...tlCovGet(q,k),en]);try{uvATouch(k,tt)}catch(er){}}}
function tlEnvMove(x,y,e){const E=TL.E;if(!E.go){if(Math.hypot(x-E.x0,y-E.y0)<4)return;E.go=true;if(TL.es.size>1&&TL.es.has(E.key)&&!(e&&e.altKey))tlMultiInit(E)}
  if(E.multi&&E.multi.length>1){tlMultiMove(E,x,e);return}
  E.hit=new Set();E.n=0;E.plan=[];
  const content=!!(e&&(e.metaKey||e.ctrlKey));/* Cmd/Ctrl: slide only the automation inside its block */
  const b=V.x+(x-X0)/V.ppb,ti=trackAt(y-AY+V.y),tt=content?E.t:(S.tracks[ti]&&!HIDT.has(S.tracks[ti])?S.tracks[ti]:null),k=E.k;E.py=y;E.tt=tt;E.content=content;
  const B0=E.B0,P=E.p0,raw=b-E.b0,free=!!(e&&(e.shiftKey||e.altKey));let db=gsnDelta(raw,free,E.b0)/* task GSN */;
  if(content)db=clamp(db,B0.s-P[0].b,B0.e-P[P.length-1].b);/* the dots stay inside their block */
  if(!E.ov)tlOvMake(E,!!(e&&e.altKey),{left:e.clientX/(ZOOM||1)-x,top:e.clientY/(ZOOM||1)-y});/* once: the source lane drops its envelope and one light element takes its place in the hand */
  tlOvPos(E,x,y,raw);if(!tt)return;
  const bs=E.c.start+B0.s+(content?0:db),be=E.c.start+B0.e+(content?0:db);let tc=null,bo=-1,bd=1e9;
  if(content)tc=E.c;else for(const c of tt.clips||[]){const ov=Math.min(be,c.start+c.len)-Math.max(bs,c.start);const dd=ov>0?0:Math.min(Math.abs(bs-(c.start+c.len)),Math.abs(c.start-be));if(ov>bo&&ov>0||(bo<=0&&ov<=0&&dd<bd)){if(ov>0)bo=ov;else{bo=0;bd=dd}tc=c}}
  if(!tc)return;
  const ap=P.map(q=>Object.assign({},q,{b:q.b+E.c.start+db})),ins=ap.map(q=>Object.assign({},q,{b:q.b-tc.start})),nb={s:bs-tc.start,e:be-tc.start};
  const keepOld=content?!(tc===E.c&&!(e&&e.altKey)):true,L0=keepOld?(tc.env&&tc.env[k]||[]):[],old=L0.length&&!content?tlBox(tc,k):null;
  const L=content?ins:[...L0.filter(q=>q.b<nb.s-1e-6||q.b>nb.e+1e-6),...ins].sort((p,q)=>p.b-q.b),box=old?{s:Math.min(old.s,nb.s),e:Math.max(old.e,nb.e)}:nb;
  const gone=L0.filter(q=>q.b>=nb.s-1e-6&&q.b<=nb.e+1e-6);E.plan.push({c:tc,L,box,nb,cov:L0.length&&!content?{by:tc.id,s:nb.s,e:nb.e,dots:gone.map(q=>Object.assign({},q)),ob:tc.envBox&&tc.envBox[k]?Object.assign({},tc.envBox[k]):null}:null});E.hit.add(tc);E.n=ins.length;E.rep=!content&&L0.some(q=>q.b>=nb.s-1e-6&&q.b<=nb.e+1e-6);/* an envelope already under the block gets replaced: shown live by the held block covering it (opaque), written only on drop */E.ap=ap;
  const j=(tt.lanes||[]).indexOf(k),it=S.tracks.indexOf(tt);if(it>=0){E.land={top:AY+TRY[it]+V.th+Math.max(0,j)*LH-V.y,x0:X0+(bs-V.x)*V.ppb,x1:X0+(be-V.x)*V.ppb};tlOvLand(E)}}

function tlEnvDrop(E){for(const r of E.plan){r.c.env=r.c.env||{};r.c.env[E.k]=r.L;tlSetBox(r.c,E.k,r.box);if(r.cov)tlCovSet(r.c,E.k,[...tlCovGet(r.c,E.k),r.cov]);if(E.tt&&r.nb&&!E.content)tlCoverOthers(E.tt,r.c,E.k,r.nb)}tlEdSync(E.k);const tt=E.tt;if(tt&&!(tt.lanes||[]).includes(E.k)){tt.lanes=[...(tt.lanes||[]),E.k];layoutRows();renderHeaders()}}
/* the held envelope is ONE light element (an inline SVG built once) moved by a transform from the pointer, plus one dashed outline for where it lands:
   no arrangement redraw, no layout and no lane added while moving (Ilja, 11 Dec: it lagged like 5 fps). The lane for a new track is added on drop. */
function tlOvMake(E,alt,R){const k=E.k,c=E.c,B=E.B0,P=E.p0,w=Math.max(2,(B.e-B.s)*V.ppb),col=dsAutoCol(k),vy=v=>3+tlD(k)+(1-v)*(LH-6-tlD(k)),px=b=>(b-B.s)*V.ppb;
  let d='M0 '+vy(envAt(P,B.s,.5)).toFixed(1);const n=Math.min(300,Math.ceil(w/3));for(let i=1;i<=n;i++){const b=B.s+(B.e-B.s)*i/n;d+='L'+(i/n*w).toFixed(1)+' '+vy(envAt(P,b,.5)).toFixed(1)}
  const dots=P.map(q=>`<circle cx="${px(q.b).toFixed(1)}" cy="${vy(q.v).toFixed(1)}" r="2.5"/>`).join('');
  const el=document.createElement('div');el.style.cssText='position:fixed;left:0;top:0;z-index:99999;pointer-events:none;transform-origin:0 0;width:'+w+'px;height:'+LH+'px';
  el.innerHTML=`<svg width="${w}" height="${LH}" style="display:block;overflow:visible"><rect width="${w}" height="${LH}" fill="${col}" fill-opacity=".16"/><path d="${d}" fill="none" stroke="${col}" stroke-width="1.6"/><g fill="${col}">${dots}</g><rect width="${w}" height="${TLBH}" fill="${col}" fill-opacity=".8"/><text x="4" y="${TLBH/2+3}" font-size="8" font-family="Inter,system-ui,sans-serif" fill="#14151a">${ENVNAME[k]||k}</text></svg>`;
  const ol=document.createElement('div');ol.style.cssText='position:fixed;left:0;top:0;z-index:99998;pointer-events:none;transform-origin:0 0;box-sizing:border-box;border:1.2px dashed '+col+';display:none;height:'+LH+'px';
  document.body.append(el,ol);E.ov={el,ol,R,z:ZOOM||1};
  if(!alt)tlLift(c,k,E.pt);dirty=true;tlEdSync(k);try{uvATouch(k,E.t)}catch(er){}}
function tlOvPos(E,x,y,raw){const o=E.ov;if(!o)return;o.el.style.background='';const L=X0+(E.c.start+E.B0.s+raw-V.x)*V.ppb,T=y-(E.oy??5);o.el.style.transform=`translate(${o.R.left+L}px,${o.R.top+T}px)`}/* the page runs under html zoom: fixed elements are in page px, so no extra scale (the first version doubled the UI scale) */
/* the held block snaps to where it would land (bar by bar / the grid, on the track under the pointer) and shows exactly that; with no valid landing it follows the pointer freely */
function tlOvLand(E){const o=E.ov,L=E.land;if(!o||!L||!E.n)return;o.el.style.background=E.rep?'#15161b':'';o.el.style.transform=`translate(${o.R.left+L.x0}px,${o.R.top+L.top}px)`}
function tlOvKill(E){if(E.ov){E.ov.el.remove();E.ov.ol.remove();E.ov=null}}
/* the ghost: the dragged envelope drawn where it would land, dashed, on the hovered track's lane (or right at the pointer) */
/* one envelope only (Ilja, 11 Dec): over a clip it shows just where it lands (drawn by the lane itself); off any clip it is drawn in the hand,
   exactly as it was, under the pointer */
function tlGhost(g,w){const E=TL.E;if(!E||!E.go||!E.hand)return;if(E.land){const L=E.land;g.save();g.setLineDash([4,3]);g.strokeStyle=dsAutoCol(E.k);g.globalAlpha=.8;g.lineWidth=1.2;g.strokeRect(L.x0,L.top+1,Math.max(2,L.x1-L.x0),LH-2);g.restore()}const top=E.py-(E.oy??5),H=E.hand;const col=dsAutoCol(E.k),px=b=>X0+(b-V.x)*V.ppb,py=v=>top+3+(1-v)*(LH-6);
  const x0=px(E.hb.s),x1=px(E.hb.e);g.save();g.beginPath();g.rect(Math.max(X0,x0),AY,Math.max(0,Math.min(w,x1)-Math.max(X0,x0)),1e5);g.clip();
  g.globalAlpha=.9;g.fillStyle=col+'40';g.fillRect(x0,top,x1-x0,LH);g.globalAlpha=1;g.beginPath();g.moveTo(x0,py(H[0].v));envTrace(g,H,px,py);g.lineTo(x1,py(H[H.length-1].v));
  g.strokeStyle=col;g.lineWidth=1.6;g.globalAlpha=.95;g.stroke();
  g.fillStyle=col;for(const q of H){g.beginPath();g.arc(px(q.b),py(q.v),2.5,0,7);g.fill()}
  g.fillStyle=col+'cc';g.fillRect(x0,top+1,x1-x0,TLBH);g.font='500 8px Inter,system-ui,sans-serif';g.textBaseline='middle';g.fillStyle='#14151a';g.fillText(ENVNAME[E.k]||E.k,x0+4,top+1+TLBH/2);g.restore()}
/* right-click a dot = select it (Shift or Cmd adds); Delete removes the selected dots; Alt-drag on a line moves that segment up or down (Ilja, 11 Dec) */
function tlDotAt(x,y){if(x<X0)return null;const LA=laneAt(x,y);if(!LA)return null;const D=tlD(LA.k),vy=v=>LA.top+3+D+(1-v)*(LH-6-D);
  if(LA.k.startsWith('p:')){const id=LA.k.slice(2),pts=(S.pauto||{})[id];if(!pts)return null;for(const q of pts)if(Math.hypot(X0+(q.b-V.x)*V.ppb-x,vy(q.v)-y)<9)return{LA,id,pts,q}}
  else{const c=laneClip(LA.t,V.x+(x-X0)/V.ppb),pts=c&&c.env&&c.env[LA.k];if(!pts)return null;const x0=X0+(c.start-V.x)*V.ppb;for(const q of pts)if(Math.hypot(x0+q.b*V.ppb-x,vy(q.v)-y)<9)return{LA,c,pts,q}}return null}
function tlSegAt(x,y){if(x<X0)return null;const LA=laneAt(x,y);if(!LA)return null;const D=tlD(LA.k),vy=v=>LA.top+3+D+(1-v)*(LH-6-D);let pts,off=0,id=null,c=null;
  if(LA.k.startsWith('p:')){id=LA.k.slice(2);pts=(S.pauto||{})[id]}else{c=laneClip(LA.t,V.x+(x-X0)/V.ppb);pts=c&&c.env&&c.env[LA.k];if(c)off=c.start}
  if(!pts||pts.length<2)return null;const bb=V.x+(x-X0)/V.ppb-off;for(let i=1;i<pts.length;i++){const a=pts[i-1],z=pts[i];if(bb<a.b||bb>z.b)continue;
    if(Math.abs(X0+(off+a.b-V.x)*V.ppb-x)<9||Math.abs(X0+(off+z.b-V.x)*V.ppb-x)<9)return null;if(Math.abs(vy(envAt(pts,bb,.5))-y)<9)return{LA,id,c,a,z,D};return null}return null}
/* a selection holds dots of ONE envelope only (Ilja, 11 Dec): an envelope = one clip's lane, and inside it the cover part or the covered part */
function tlGrpMap(){const M=new Map();for(const t of S.tracks)for(const c of t.clips||[])for(const k in c.env||{}){const P=c.env[k];if(!P||k.startsWith('p:'))continue;const pc=c.envCov&&c.envCov[k]?tlPieces(c,k):null;if(pc)pc.forEach((g,i)=>{for(const q of g.pts)M.set(q,c.id+'|'+k+'|'+i)});else for(const q of P)M.set(q,c.id+'|'+k)}return M}
addEventListener('contextmenu',e=>{if(e.target!==arr||(typeof RS!=='undefined'&&RS&&!RS.fake)||performance.now()-RSEND<450)return;const{x,y}=arrPt(e),H=tlDotAt(x,y);if(!H)return;
  const add=e.shiftKey||e.metaKey||e.ctrlKey;if(!add){/* several dots selected: right-click one of them for the shape menu of all their segments (Ilja, 11 Dec) */const SS=H.id?(uvAInSel(H.id)?PSEL.set:null):TL.sel;if(SS&&SS.size>1&&SS.has(H.q)){const last=H.pts[H.pts.length-1],a=H.pts.find(q=>SS.has(q)&&q!==last);if(a){e.preventDefault();e.stopImmediatePropagation();tlShapeMenu(e.clientX,e.clientY,{id:H.id,LA:H.LA,pts:H.pts,a,c:H.c});return}}}
  e.preventDefault();e.stopImmediatePropagation();
  if(H.id){TL.sel=new Set();if(!uvAInSel(H.id)||!add){PSEL.id=H.id;PSEL.ids=null;if(!add||!uvAInSel(H.id))PSEL.set=new Set()}if(add&&PSEL.set.has(H.q))PSEL.set.delete(H.q);else PSEL.set.add(H.q)}
  else{if(PSEL.set.size)PSEL.set=new Set();if(!add)TL.sel=new Set();if(add&&TL.sel.size){const GM=tlGrpMap(),g=GM.get(H.q);if([...TL.sel].some(q=>GM.get(q)!==g))TL.sel=new Set()}if(add&&TL.sel.has(H.q))TL.sel.delete(H.q);else TL.sel.add(H.q)}
  dirty=true;try{uvATouch(H.LA.k,H.LA.t)}catch(er){}},true);
addEventListener('keydown',e=>{if((e.key!=='Delete'&&e.key!=='Backspace')||!TL.sel.size||/INPUT|TEXTAREA|SELECT/.test(document.activeElement&&document.activeElement.tagName))return;
  let n=0;for(const t of S.tracks)for(const c of t.clips||[])for(const k in c.env||{})if(c.env[k].some(q=>TL.sel.has(q)))n++;if(!n)return;e.preventDefault();e.stopImmediatePropagation();pushUndo();
  for(const t of S.tracks)for(const c of t.clips||[])for(const k in c.env||{}){const L=c.env[k];if(L.some(q=>TL.sel.has(q))){c.env[k]=L.filter(q=>!TL.sel.has(q));try{uvATouch(k,t)}catch(er){}}}TL.sel=new Set();changed(false);dirty=true},true);
addEventListener('pointerdown',e=>{if(e.button!==0||e.target!==arr||TL.E||TL.T||TL.G)return;const{x,y}=arrPt(e);
  if(e.altKey&&!e.shiftKey){const G=tlSegAt(x,y);if(G){e.preventDefault();e.stopImmediatePropagation();pushUndo();try{arr.setPointerCapture(e.pointerId)}catch(er){}TL.G={...G,y0:y,va:G.a.v,vz:G.z.v};arr.style.cursor='ns-resize';return}}
  if(TL.sel.size&&!tlTrimHit(x,y)){const H=tlDotAt(x,y);if(!H||!TL.sel.has(H.q)){TL.sel=new Set();dirty=true}}
  if(TL.es.size&&!e.shiftKey&&!e.metaKey&&!e.ctrlKey&&!tlTrimHit(x,y)){TL.es=new Set();dirty=true}},true);
addEventListener('keydown',e=>{if((e.key!=='Delete'&&e.key!=='Backspace')||TL.sel.size||!TL.es.size||/INPUT|TEXTAREA|SELECT/.test(document.activeElement&&document.activeElement.tagName))return;e.preventDefault();e.stopImmediatePropagation();pushUndo();
  for(const key of TL.es){const i=key.indexOf('|'),cid=key.slice(0,i),k=key.slice(i+1);for(const t of S.tracks)for(const c of t.clips||[])if(c.id===cid&&c.env&&c.env[k]){const ow=tlCovGet(c,k).filter(x=>x.by===c.id);if(ow.length)tlLiftApply(c,k,{mode:'cov',en:ow[ow.length-1]});else{delete c.env[k];tlBoxSet(c,k,null);tlRestoreFor(c,k)}try{uvATouch(k,t)}catch(er){}}}TL.es=new Set();changed(false);dirty=true},true);
addEventListener('pointermove',e=>{const G=TL.G;if(!G)return;e.stopImmediatePropagation();const{y}=arrPt(e),dv=clamp(-(y-G.y0)/(LH-6-G.D),-Math.min(G.va,G.vz),1-Math.max(G.va,G.vz));G.a.v=G.va+dv;G.z.v=G.vz+dv;arr.style.cursor='ns-resize';dirty=true;try{uvATouch(G.LA.k,G.LA.t)}catch(er){}if(G.id)try{paPrev(G.id,envAt((S.pauto||{})[G.id]||[],curDisp(),.5))}catch(er){}},true);
addEventListener('pointerup',()=>{const G=TL.G;if(!G)return;TL.G=null;arr.style.cursor='';dirty=true;try{uvATouch(G.LA.k,G.LA.t)}catch(er){}changed(!G.id)},true);
/* a tooltip on the trim handle (native title, after the usual short hover) */
const TLTRIM='Handle: drag up or down to move this whole automation (or only the dots you right-clicked). Shift-drag stretches it from its middle. Alt-drag a line moves just that segment.';
function tlTip(T){if(T){if(arr.title!==T){TL.tip0=arr.title;arr.title=T}}else if(arr.title===TLTRIM||arr.title===TLGRIP||arr.title===TLEDGE||arr.title===TLICON)arr.title=TL.tip0||''}
addEventListener('pointermove',e=>{if(TL.W){e.stopImmediatePropagation();const{x}=arrPt(e);try{tlEdgeMove(x,e)}catch(er){console.error('task TLA edge',er)}arr.style.cursor='ew-resize';return}
  if(TL.E){/* while an envelope is held only it moves: nothing else hears the pointer */e.stopImmediatePropagation();const{x,y}=arrPt(e);try{tlEnvMove(x,y,e)}catch(er){console.error('task TLA move',er)}arr.style.cursor='grabbing';return}
  const T=TL.T;if(!T){/* the hand only over the handle itself (Ilja): grab over a visible handle, move over an envelope's top bar, and our cursor is taken back as soon as the pointer leaves */
    if(e.target===arr&&!e.buttons){const{x,y}=arrPt(e);{const hk=tlHv(x,y),LA=laneAt(x,y);tlHvSet(hk,LA&&LA.t,LA&&LA.k)}const oH=tlTrimHit(x,y),iH=oH?null:tlIconHit(x,y),eH=oH||iH?null:tlEdgeHit(x,y),gH=oH||eH||iH?null:tlGripHit(x,y),c=iH?'pointer':eH?'ew-resize':oH||gH||tlOut(x,y)?'grab':'';tlTip(oH?TLTRIM:iH?TLICON:eH?TLEDGE:gH?TLGRIP:'');if(c){arr.style.cursor=c;TL.cur=c;TL.curX=1}else if(TL.cur){if(arr.style.cursor===TL.cur)arr.style.cursor='';TL.cur=''}}return}
  const{y}=arrPt(e),dv=-(y-T.y0)/Math.max(1,LH-6),R=T.rc.R;T.dy=y-T.y0;
  if(e.shiftKey){R.k=Math.max(0,T.k0*(1+dv*2));R.d=T.d0;T.lab='×'+R.k.toFixed(2)}else{R.d=T.d0+dv;R.k=T.k0;T.lab=(R.d>=0?'+':'')+Math.round(R.d*100)+'%'}
  T.pts.forEach((q,i)=>{q.v=clamp(R.m+(R.o[i]-R.m)*R.k+R.d,0,1)});
  dirty=true;try{uvATouch(T.k,T.t)}catch(err){}if(T.id)try{paPrev(T.id,envAt(T.pts,curDisp(),.5))}catch(err){}},true);
/* the lane's own hover code runs after ours and sets its pencil or hand: over a handle ours is put back last (bubble phase) */
addEventListener('pointermove',()=>{if(TL.curX&&TL.cur&&!TL.T&&!TL.E&&!TL.W){arr.style.cursor=TL.cur}TL.curX=0});
addEventListener('pointerup',()=>{if(TL.W){const W=TL.W;TL.W=null;arr.style.cursor='';TL.cur='';dirty=true;{const c=W.c,k=W.k;if(W.stash){(c.envFull=c.envFull||{})[k]={full:W.stash.full,sig:JSON.stringify(c.env[k])}}else if(c.envFull){delete c.envFull[k];if(!Object.keys(c.envFull).length)delete c.envFull}}tlEdSync(W.k);try{uvATouch(W.k,W.t)}catch(er){}changed(true);return}
  if(TL.E){const E=TL.E;TL.E=null;arr.style.cursor='';tlOvKill(E);
    if(E.go&&E.multi&&E.multi.length>1){dirty=true;changed(true);return}
    if(!E.go){if(E.mod&&E.was)TL.es.delete(E.key);else if(!E.mod&&E.was&&TL.es.size>1)TL.es=new Set([E.key]);dirty=true}
    else if(!E.n){tlUndoMove(E);for(const r of E.tmp)r.t.lanes=r.t.lanes.filter(q=>q!==r.k);if(E.tmp.length){layoutRows();renderHeaders()}toast('Envelope not moved: drop it over a clip')}
    else{tlEnvDrop(E);let re=false;for(const r of E.tmp)if(![...E.hit].some(c=>(r.t.clips||[]).includes(c))){r.t.lanes=r.t.lanes.filter(q=>q!==r.k);re=true}if(re){layoutRows();renderHeaders()}
      if(E.tt&&E.tt!==E.t)toast('Envelope moved to '+E.tt.name)}
    dirty=true;changed(true);return}
  if(!TL.T)return;const T=TL.T;TL.T=null;arr.style.cursor='';TL.cur='';{const R=T.rc.R;if(Math.abs(R.d)<1e-6&&Math.abs(R.k-1)<1e-6){delete T.rc.st[T.rc.key];if(T.id&&S.pautoTrim&&!Object.keys(S.pautoTrim).length)delete S.pautoTrim}}dirty=true;try{uvATouch(T.k,T.t)}catch(e){}changed(!T.id)},true);
addEventListener('pointercancel',()=>{if(TL.W){const W=TL.W;TL.W=null;W.c.env[W.k]=W.cur;tlBoxSet(W.c,W.k,W.box0);arr.style.cursor='';dirty=true;return}
  if(TL.E){const E=TL.E;TL.E=null;tlOvKill(E);if(E.go){if(E.multi&&E.multi.length>1)tlMultiUndo(E);else tlUndoMove(E)}dirty=true;arr.style.cursor=''}},true);
/* right-drag box (Ilja, 11 Dec): picks the dots of ONE automation, the one you are aiming at: the lane under the point where the drag started (if it has dots in the
   box), else the lane with most dots in it. Works on clip envelope lanes and parameter lanes; Shift adds to what was selected. The up/down handle then moves them. */
uvAMarq=function(R){const r=R.rect;if(!r)return;if(R.tlb===undefined)R.tlb=R.sh?{p:new Set(PSEL.set),e:new Set(TL.sel),id:PSEL.id}:null;
  const C=[],GM=tlGrpMap();S.tracks.forEach((t,i)=>{if(HIDT.has(t)||!t.lanes)return;t.lanes.forEach((k,j)=>{if(k==='+'||k.startsWith('tk:'))return;const top=AY+TRY[i]+V.th+j*LH-V.y;if(top>r.y1||top+LH<r.y0)return;const D=tlD(k),vy=v=>top+3+D+(1-v)*(LH-6-D),dots=[],id=k.startsWith('p:')?k.slice(2):null;
    const test=(q,px)=>{const py=vy(q.v);if(px>=r.x0&&px<=r.x1&&py>=r.y0&&py<=r.y1)dots.push(q)};
    if(id){for(const q of(S.pauto||{})[id]||[])test(q,X0+(q.b-V.x)*V.ppb)}else{const gs=new Map();for(const c of t.clips||[]){const P=c.env&&c.env[k];if(!P)continue;const x0=X0+(c.start-V.x)*V.ppb;for(const q of P){const n=dots.length;test(q,x0+q.b*V.ppb);if(dots.length>n){const g=GM.get(q);if(!gs.has(g))gs.set(g,[]);gs.get(g).push(q);dots.pop()}}}
      for(const[g,ds]of gs)C.push({t,k,id,dots:ds,g,sel:TL.es.has(g.split('|').slice(0,2).join('|')),start:R.y0>=top&&R.y0<top+LH});return}
    C.push({t,k,id,dots,start:R.y0>=top&&R.y0<top+LH})})});
  const keepG=R.tlb&&R.tlb.e.size?GM.get([...R.tlb.e][0]):null,cand=keepG?C.filter(c=>c.g===keepG):C,rank=a=>(a.sel?2:0)+(a.start?1:0);let pick=cand.filter(c=>c.dots.length).sort((a,b)=>rank(b)-rank(a)||b.dots.length-a.dots.length)[0]||null;
  const oldP=PSEL.set,oldE=TL.sel;let nP=new Set(),nE=new Set(),nid=PSEL.id;
  if(R.tlb){nP=new Set(R.tlb.p);nE=new Set(R.tlb.e);nid=R.tlb.id}
  if(pick){if(pick.id){if(!R.tlb||!R.tlb.p.size)nE=new Set();nid=pick.id;for(const q of pick.dots)nP.add(q);if(R.tlb&&R.tlb.e.size&&!R.tlb.p.size)nP=new Set(pick.dots)}else{if(!R.tlb||!R.tlb.e.size)nP=new Set();for(const q of pick.dots)nE.add(q)}}
  const same=(a,b)=>a.size===b.size&&[...a].every(q=>b.has(q));UVAS.pt=0;if(same(oldP,nP)&&same(oldE,nE))return;
  const touch=new Set(C.map(c=>c.t.id+'|'+c.k));for(const c of C)if(touch.has(c.t.id+'|'+c.k))try{uvATouch(c.k,c.t)}catch(er){}
  PSEL.set=nP;PSEL.ids=null;PSEL.id=nid;TL.sel=nE;dirty=true};
/* ONE normalise step (Ilja, 11 Dec: the non-destructive parts were scattered): after any change, every clip's envelope records agree with its dots:
   no block / cover pieces / stash for an envelope that has no dots, no cover from a clip that no longer exists or with no length, no stale full-list stash, dots in time order.
   Drawing, playback, hit tests and the editor all read the same envBox / envCov through tlBox / tlPieces, so they can only see what is left here. */
function tlNormAll(){let ids=null,n=0;for(const t of S.tracks)for(const c of t.clips||[]){if(!c.envCov&&!c.envBox&&!c.envFull&&!c.env)continue;const ks=new Set([...Object.keys(c.env||{}),...Object.keys(c.envCov||{}),...Object.keys(c.envBox||{}),...Object.keys(c.envFull||{})]);
  for(const k of ks){const P=c.env&&c.env[k];if(k.startsWith('p:'))continue;
    if(P&&P.length>1){for(let i=1;i<P.length;i++)if(P[i].b<P[i-1].b-1e-9){P.sort((a,z)=>a.b-z.b);n++;break}}
    if(!P||!P.length){if(c.envBox&&c.envBox[k]){delete c.envBox[k];n++}if(c.envCov&&c.envCov[k]){delete c.envCov[k];n++}if(c.envFull&&c.envFull[k]){delete c.envFull[k];n++}continue}
    if(c.envCov&&c.envCov[k]){if(!ids){ids=new Set();for(const tt of S.tracks)for(const cc of tt.clips||[])ids.add(cc.id)}const L=c.envCov[k].filter(en=>en.e>en.s+1e-6&&ids.has(en.by));if(L.length!==c.envCov[k].length){n++;if(L.length)c.envCov[k]=L;else delete c.envCov[k]}}
    if(c.envFull&&c.envFull[k]&&c.envFull[k].sig!==JSON.stringify(P)){delete c.envFull[k];n++}
    const B=c.envBox&&c.envBox[k];if(B&&!(B.e>B.s+1e-6)){delete c.envBox[k];n++}}
  for(const q of['envCov','envBox','envFull'])if(c[q]&&!Object.keys(c[q]).length){delete c[q]}}
  return n}
{const _c=changed;changed=function(){const r=_c.apply(this,arguments);try{if(tlNormAll())dirty=true}catch(e){console.error('task TLA norm',e)}return r}}
/* ===== end of task TLA ===== */
