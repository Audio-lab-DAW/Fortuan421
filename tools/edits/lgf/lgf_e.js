/*LGF-E*/ /* task LGF round E (Ilja, 12 Dec): Logic's two tools. A left-click tool and a right-click tool, chosen from two menus on the top bar (T opens both at the mouse).
   The right-click tool "Menu" keeps today's right-click menu and right-drag select. Tools act on clips in the track rows only (not lanes, not the ruler).
   A range (Ctrl right-drag, or the Marquee tool) is drawn plainer and its right-click menu has Logic's range actions. */
const LGT={tools:[['pointer','Pointer','Select, move and resize, as usual','M4 2l8.2 7.2-3.6.4 2.1 4.1-1.7.9-2.1-4.2L4 13z',1],['pencil','Pencil','Click an empty spot on an instrument track: a one-bar MIDI clip','M3 13l.8-3.2 7.4-7.4 2.4 2.4-7.4 7.4zM9.8 3.8l2.4 2.4'],
  ['scissors','Scissors','Click a clip to cut it there (Alt: no snap)','M5 13.2a1.9 1.9 0 1 0 0-.1M11 13.2a1.9 1.9 0 1 0 0-.1M6.2 11.6L12.5 2M9.8 11.6L3.5 2'],['glue','Glue','Click a clip to join it with the next clip on its track','M1.5 5h5.5v6H1.5zM9 5h5.5v6H9zM7 8h2'],
  ['eraser','Eraser','Click a clip to delete it','M2.5 10.5l6.5-6.5 4.5 4.5-4.5 4.5H5zM7.5 13h6'],['mute','Mute','Click a clip to mute or unmute it','M2.5 6h3l4-3v10l-4-3h-3zM11.5 6l3.5 4M15 6l-3.5 4'],
  ['fade','Fade','Drag on an audio clip: fade in on its first half, fade out on its second','M1.5 13.5C7.5 13.5 8.5 2.5 14.5 2.5M1.5 13.5h13'],['marquee','Marquee','Drag a range over parts of clips on several tracks','M8 1.5v13M1.5 8h13M4.5 4.5h7v7h-7z']],
  menuT:['menu','Menu','Right-click menu and right-drag select, as before','M3 4h10M3 8h10M3 12h10'],mx:0,my:0,noCtx:0};
function lgtCur(k){const v=k==='r'?UI.lgtR:UI.lgtL,ok=LGT.tools.some(o=>o[0]===v)||(k==='r'&&v==='menu');return ok?v:(k==='r'?'menu':'pointer')}
function lgtDef(v){return v==='menu'?LGT.menuT:LGT.tools.find(o=>o[0]===v)}
function lgtIc(v,cls){const o=lgtDef(v);if(!o)return'';const fill=v==='pointer';return'<svg class="'+(cls||'ti')+'" viewBox="0 0 16 16" aria-hidden="true"><path d="'+o[3]+'" fill="'+(fill?'currentColor':'none')+'" stroke="'+(fill?'none':'currentColor')+'" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"/></svg>'}
function lgtSet(k,v){if(k==='r')UI.lgtR=v==='menu'?undefined:v;else UI.lgtL=v==='pointer'?undefined:v;try{saveUI()}catch(e){}lgtPaint();toast((k==='r'?'Right-click':'Left-click')+' tool: '+lgtDef(v)[1]+'.')}
function lgtItems(k){const cur=lgtCur(k),L=k==='r'?[LGT.menuT,...LGT.tools.filter(o=>o[0]!=='pointer')]:LGT.tools;return L.map(o=>({label:o[1],sub:o[2],ic:lgtIc(o[0]),check:cur===o[0],act:()=>lgtSet(k,o[0])}))}
function lgtMenu(k,cx,cy){openMenu(cx,cy,[{head:k==='r'?'Right-click tool':'Left-click tool'},...lgtItems(k)])}
function lgtBoth(cx,cy){openMenu(cx,cy,[{head:'Left-click tool'},...lgtItems('l'),'-',{head:'Right-click tool'},...lgtItems('r')]);return true}
function lgtPaint(){for(const k of['l','r']){const b=document.getElementById(k==='r'?'bToolR':'bToolL');if(!b)continue;const v=lgtCur(k),o=lgtDef(v);b.querySelector('.lgtic').innerHTML=lgtIc(v);b.setAttribute('aria-label',(k==='r'?'Right-click tool: ':'Left-click tool: ')+o[1]);b.classList.toggle('on',k==='r'?v!=='menu':v!=='pointer')}
  document.body.dataset.lgt=lgtCur('l')}
function lgtMount(){if(document.getElementById('lgtgrp'))return;const dg=document.getElementById('lgfdrg')||document.getElementById('gsngrp');if(!dg)return;const g=document.createElement('div');g.className='cb';g.id='lgtgrp';g.setAttribute('role','group');g.setAttribute('aria-label','Tools');
  const mouse=k=>'<svg class="lgtms" viewBox="0 0 10 14" aria-hidden="true"><rect x="1" y="1" width="8" height="12" rx="4" fill="none" stroke="currentColor" stroke-width="1.1"/><path d="'+(k==='l'?'M5 1v5H1V5a4 4 0 0 1 4-4z':'M5 1v5h4V5a4 4 0 0 0-4-4z')+'" fill="currentColor"/></svg>';
  const chev='<svg class="gsnc" viewBox="0 0 10 10" aria-hidden="true"><path d="M2.5 4l2.5 2.5L7.5 4" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"/></svg>';
  g.innerHTML='<button id="bToolL" type="button" aria-haspopup="menu" title="Left-click tool (T: both tool lists at the mouse)">'+mouse('l')+'<span class="lgtic"></span>'+chev+'</button><button id="bToolR" type="button" aria-haspopup="menu" title="Right-click tool (T: both tool lists at the mouse)">'+mouse('r')+'<span class="lgtic"></span>'+chev+'</button>';
  dg.after(g);for(const[id,k] of[['bToolL','l'],['bToolR','r']]){const b=document.getElementById(id);b.addEventListener('click',e=>{e.stopPropagation();const r=b.getBoundingClientRect();lgtMenu(k,r.left,r.bottom+4)});b.addEventListener('contextmenu',e=>{e.preventDefault();lgtSet(k,k==='r'?'menu':'pointer')})}lgtPaint()}
setTimeout(lgtMount,0);setTimeout(lgtMount,1700);
{const cur=p=>'url("data:image/svg+xml;utf8,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="20" height="20" viewBox="0 0 16 16"><path d="'+p+'" fill="none" stroke="#000" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"/><path d="'+p+'" fill="none" stroke="#fff" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"/></svg>')+'") 8 8';
  let css='#ptabs>#lgtgrp{order:1;margin-right:6px!important;display:flex;gap:2px}#lgtgrp button{display:flex!important;align-items:center;gap:3px;width:auto!important;padding:0 5px!important;color:#cfe8ff}#lgtgrp .lgtms{width:8px;height:12px;opacity:.75}#lgtgrp .lgtic{display:flex}#lgtgrp .lgtic svg{width:15px;height:15px}#lgtgrp button.on .lgtic{color:#f5c84c}#lgtgrp .gsnc{width:10px;height:10px;opacity:.7}';
  for(const o of LGT.tools)if(o[0]!=='pointer')css+='body[data-lgt="'+o[0]+'"] #arr.lgtzone{cursor:'+(o[0]==='marquee'?'crosshair':cur(o[3])+','+'crosshair')+'!important}';
  const st=document.createElement('style');st.textContent=css;document.head.appendChild(st)}
function lgtZone(x,y){return y>=AY&&x>=X0&&!(typeof laneAt==='function'&&laneAt(x,y))&&(y-AY+V.y)<TOTH}
addEventListener('pointermove',e=>{LGT.mx=e.clientX;LGT.my=e.clientY;if(e.target!==arr||e.buttons)return;if(lgtCur('l')==='pointer'){if(arr.classList.contains('lgtzone'))arr.classList.remove('lgtzone');return}const{x,y}=arrPt(e),z=lgtZone(x,y);if(arr.classList.contains('lgtzone')!==z)arr.classList.toggle('lgtzone',z)},{passive:true});
function lgtGlue(t,c){const n=t.clips.filter(k=>k!==c&&k.start>=c.start+1e-6&&!!k.notes===!!c.notes).sort((p,q)=>p.start-q.start)[0];if(!n){toast('No clip after this one on its track to join.');return}
  if(!c.notes){if(typeof ftX6Glue==='function'){ftX6Glue(t,[c,n])}return}
  pushUndo();const d=n.start-c.start;for(const q of n.notes||[]){const s=q.s-(n.off||0);if(s<-1e-6||s>=n.len-1e-6)continue;c.notes.push({...q,s:s+d+(c.off||0)})}c.len=+(n.start+n.len-c.start).toFixed(6);t.clips=t.clips.filter(k=>k!==n);changed(true);toast('Joined into one clip.')}
function lgtAct(tool,e,x,y){const b=V.x+(x-X0)/V.ppb,H=arrHit(x,y),c=H&&H.c,t=H&&H.t;
  if(tool==='marquee'){const i=trackAt(y-AY+V.y);SELR=null;RS={x0:x,y0:y,b0:b,r0:clamp(i,0,S.tracks.length-1),moved:false,alt:true,tool:1,sh:e.shiftKey,yc0:y-AY+V.y,base:new Set()};arr.setPointerCapture(e.pointerId);return true}
  if(tool==='pencil'){if(c)return false;if(!t||t.kind!=='inst'&&t.kind!=='midi'&&!(t.kind!=='audio'&&t.kind!=='group'&&t.kind!=='return'))return false;pushUndo();const st=Math.max(0,Math.floor(snapA(b,e.altKey)/4)*4),nc=mkClip({start:st,len:4,name:t.name,notes:[]});t.clips.push(nc);selC=nc.id;changed(true);return true}
  if(!c)return false;
  if(tool==='scissors'){pushUndo();if(splitClip(t,c,snapA(b,e.altKey))){changed(true);dirty=true}else UNDO.pop();return true}
  if(tool==='eraser'){pushUndo();t.clips=t.clips.filter(q=>q!==c);if(selC===c.id)selC=null;SELCS.delete(c.id);changed(true);return true}
  if(tool==='mute'){pushUndo();c.mute=!c.mute;changed(true);return true}
  if(tool==='glue'){lgtGlue(t,c);return true}
  if(tool==='fade'){if(c.notes)return false;const G=H.G;arr.setPointerCapture(e.pointerId);ad={k:x<G.x+G.w/2?'fi':'fo',c,G,t,b0:b,pushed:false};return true}
  return false}
addEventListener('pointerdown',e=>{if(e.target!==arr)return;const k=e.button===0&&!e.ctrlKey?'l':e.button===2?'r':null;if(!k)return;const tool=lgtCur(k);if(tool==='pointer'||tool==='menu')return;const{x,y}=arrPt(e);if(!lgtZone(x,y))return;
  if(k==='r')LGT.noCtx=performance.now();if(lgtAct(tool,e,x,y)){e.preventDefault();e.stopImmediatePropagation();dirty=true}},true);
addEventListener('contextmenu',e=>{if(e.target===arr&&performance.now()-LGT.noCtx<900){e.preventDefault();e.stopImmediatePropagation()}},true);
{const _f=rsFollow;rsFollow=function(al){if(RS&&RS.tool)return false;return _f.apply(this,arguments)}}
/* Logic's range actions: right-click inside a range */
function lgtRangeMenu(cx,cy){const R={...SELR};const run=id=>{SELR={...R};const a=SCM.get(id);if(a)a.run()};setTimeout(()=>{if(!SELR){SELR={...R};dirty=true}},0);addEventListener('pointerup',()=>setTimeout(()=>{if(!SELR&&document.querySelector('.ctxm')){SELR={...R};dirty=true}},0),{once:true,capture:true});
  openMenu(cx,cy,[{head:'Range'},{label:'Cut',act:()=>run('cut')},{label:'Copy',act:()=>run('copy')},{label:'Delete',act:()=>run('del')},'-',
    {label:'Mute what is inside',act:()=>{pushUndo();const L=rangeLift({...R,r0:Math.min(R.r0,R.r1),r1:Math.max(R.r0,R.r1)});for(const q of L)q.c.mute=true;changed(true)}},
    {label:'Split clips at its edges',act:()=>{pushUndo();rangeLift({...R,r0:Math.min(R.r0,R.r1),r1:Math.max(R.r0,R.r1)});changed(true)}},'-',
    {label:'Loop this range',act:()=>{pushUndo();loopSet({a:R.b0,b:R.b1},true);if(LPV)loopCommit();changed(false)}},
    {label:'Skip this range when playing',act:()=>{pushUndo();S.skipR={a:R.b0,b:R.b1};changed(false);dirty=true}}])}
addEventListener('pointerdown',e=>{LGT.keepR=null;if(e.target!==arr||e.button!==2||lgtCur('r')!=='menu'||!SELR||rsNarrow(SELR))return;const{x,y}=arrPt(e);if(inSelR(x,y))LGT.keepR={...SELR}},true);
addEventListener('contextmenu',e=>{if(e.target!==arr||lgtCur('r')!=='menu')return;const K=LGT.keepR;LGT.keepR=null;if(K){SELR=K;dirty=true}else{if((RS&&!RS.fake)||performance.now()-RSEND<450)return;const{x,y}=arrPt(e);if(!SELR||rsNarrow(SELR)||!inSelR(x,y))return}e.preventDefault();e.stopImmediatePropagation();lgtRangeMenu(e.clientX,e.clientY)},true);
try{SCA.push({id:'tools.menu',g:'edit',l:'Tools at the mouse (left-click and right-click tool)',d:'T',ic:'M4 2l8.2 7.2-3.6.4 2.1 4.1-1.7.9-2.1-4.2L4 13z',run:()=>lgtBoth(LGT.mx||innerWidth/2,LGT.my||innerHeight/2)});SCM.set('tools.menu',SCA[SCA.length-1])}catch(e){}
/*LGF-E-END*/
