/* ===== task MCW (Ilja, 16 Dec 2026): each Mixer channel can be made wider or thinner by dragging its right edge =====
   Ilja: "make it so you can slide each channel. You can make each channel bigger, wider, or thinner, just like you can do in
   Ableton, and make sure it's smooth, so no bugging around."
   - Every channel strip (never the Master) gets a thin grip on its right edge (.mcwG). Drag = this channel's width, from 56 to
     260 points; double-click = back to the normal width (the Strip width of the Mixer settings). Compact channels keep their
     fixed narrow size (the grip hides there).
   - The width is saved with the song on the track (t.mxw, points), one undo step per drag.
   - While dragging only the dragged strip is restyled (an inline width), once per frame (the one frame batch). The dragged edge
     stays under the pointer: when every channel fits, the window grows or shrinks with it (its left edge stays); when the
     channels scroll, they move under the window. The shared picture canvas (MXC), the GPU meter canvas (GMCM) and the cables
     read their places again in that same frame. On release the width goes into one style sheet (#mcwCss, one rule per
     resized channel) and the Mixer fits once.
   - Costs nothing when idle: no loop, no timer, no observer. Off: UI.mcwX=false (no grips, saved widths ignored).
   Hooks: MCW_HOOKS.state(), MCW_HOOKS.set(trackId, width|null). */
const MCW={min:56,max:260,d:null,raf:0,css:'',n:{drag:0,frame:0,sheet:0}};
const mcwOn=()=>typeof UI!=='object'||UI.mcwX!==false;
function mcwW(t){const v=t&&+t.mxw;return v>=MCW.min&&v<=MCW.max?Math.round(v):0}
/* one rule per resized channel; :not(.mxcmp) leaves compact channels alone, the extra attribute beats the Strip width rule */
function mcwSheet(){let st=document.getElementById('mcwCss');const on=mcwOn();let css='';
  if(on&&typeof S==='object'&&S&&S.tracks)for(const t of S.tracks){const v=mcwW(t);if(v)css+='#mixWin:not(.mxcmp) .mxs>.mx[data-id="'+(window.CSS&&CSS.escape?CSS.escape(t.id):t.id)+'"]:not(.master){width:'+v+'px!important}'};
  css+=on?'#mixWin .mx>.mcwG{position:absolute;top:0;bottom:0;right:-4px;width:7px;z-index:6;cursor:ew-resize;touch-action:none;opacity:0;transition:opacity .12s}'+
    '#mixWin .mx>.mcwG::after{content:"";position:absolute;top:10%;bottom:10%;left:3px;width:1px;border-radius:1px;background:rgba(var(--bl3,90,170,255),.95)}'+
    '#mixWin .mx>.mcwG:hover,#mixWin .mx>.mcwG.on{opacity:1}#mixWin.mxcmp .mx>.mcwG,#mixWin .mx.master>.mcwG{display:none}#mixWin .mxs>.mx:not(.master){position:relative}'+
    'body.mcwDrag,body.mcwDrag *{cursor:ew-resize!important;user-select:none!important}':'#mixWin .mx>.mcwG{display:none}';
  if(!st){st=document.createElement('style');st.id='mcwCss';document.head.appendChild(st)}
  if(MCW.css!==css){MCW.css=css;st.textContent=css;MCW.n.sheet++}}
/* the grips: added when the Mixer is built (no per-frame work) */
function mcwGrips(ms){if(!ms||!mcwOn())return;for(const mx of ms.querySelectorAll(':scope>.mx[data-id]:not(.master)')){if(mx.lastElementChild&&mx.lastElementChild.classList.contains('mcwG'))continue;
  const g=document.createElement('i');g.className='mcwG';g.setAttribute('aria-hidden','true');g.title='Drag to make this channel wider or thinner. Double-click: back to the normal width.';mx.appendChild(g)}}
{const _r=renderMixer;renderMixer=function(){const r=_r.apply(this,arguments);try{mcwSheet();const w=document.getElementById('mixWin');if(w&&!w.hidden)mcwGrips(w.querySelector('.mxs'))}catch(e){console.error('task MCW',e)}return r}}
/* while dragging, the Mixer does not size its own window (the drag does) */
{const _a=mxAutoW;mxAutoW=function(){if(MCW.d)return;return _a.apply(this,arguments)}}
/* the shared canvases and the cables read their places again (same frame, after the width was written) */
function mcwRelayout(){try{if(typeof mxcGeo==='function'&&typeof MXC==='object'&&MXC.ok){mxcGeo();MXC.force=Math.max(MXC.force|0,2)}}catch(e){}
  try{if(typeof GMCM==='object')GMCM.geoDirty=true}catch(e){}try{if(typeof cabOn==='function'&&cabOn())cabSoon()}catch(e){}
  try{const ms=document.querySelector('#mixWin .mxs');if(ms&&typeof mxoCull==='function')mxoCull(ms,true)}catch(e){}/* strips that slide into view wake up at once */}
function mcwFrame(){MCW.raf=0;const d=MCW.d;if(!d||!d.mx.isConnected)return;MCW.n.frame++;
  const nw=Math.round(Math.max(MCW.min,Math.min(MCW.max,d.w0+(d.x-d.x0)/d.ks)));if(nw===d.cur)return;d.cur=nw;
  d.mx.style.setProperty('width',nw+'px','important');
  if(d.grow){const vw=innerWidth/d.kw;let W=d.W0+(nw-d.w0)*d.ks/d.kw;W=Math.round(Math.max(d.Wmin,Math.min(W,vw-d.L0-8)));if(W!==d.Wc){d.Wc=W;d.win.style.width=W+'px'}}
  mcwRelayout()}
function mcwStart(e,g){const mx=g.closest('.mx'),w=document.getElementById('mixWin'),id=mx&&mx.dataset.id,t=id&&S.tracks.find(x=>x.id===id);if(!t||!w)return;
  const R=mx.getBoundingClientRect(),WR=w.getBoundingClientRect(),ks=R.width/(mx.offsetWidth||1)||1,kw=WR.width/(w.offsetWidth||1)||1;
  let snap=null;try{snap=undoSnap()}catch(x){}
  MCW.d={snap,mx,g,t,id,win:w,x0:e.clientX,x:e.clientX,w0:mx.offsetWidth,cur:mx.offsetWidth,ks,kw,W0:w.offsetWidth,Wc:w.offsetWidth,L0:w.offsetLeft,Wmin:200,grow:!w.classList.contains('mxover'),pid:e.pointerId};
  MCW.n.drag++;g.classList.add('on');document.body.classList.add('mcwDrag');try{g.setPointerCapture(e.pointerId)}catch(x){}}
function mcwEnd(){const d=MCW.d;if(!d)return;MCW.d=null;if(MCW.raf){cancelAnimationFrame(MCW.raf);MCW.raf=0}
  d.g.classList.remove('on');document.body.classList.remove('mcwDrag');
  const cur=d.cur,def=mcwDef();if(cur!==d.w0){try{if(d.snap){UNDO.push(d.snap);while(UNDO.length>xtV('edit.undoSteps',80))UNDO.shift();REDO=[]}}catch(x){}if(Math.abs(cur-def)<1)delete d.t.mxw;else d.t.mxw=cur}
  mcwSheet();d.mx.style.removeProperty('width');
  if(d.grow){try{UI.win=UI.win||{};UI.win.mixWin={x:d.win.offsetLeft,y:d.win.offsetTop,w:d.win.offsetWidth,h:d.win.offsetHeight};saveUI()}catch(x){}}
  try{mxFit()}catch(x){console.error('task MCW fit',x)}try{mxAutoW()}catch(x){}mcwRelayout();
  try{if(window.LSP_HOOKS&&LSP_HOOKS.touch)LSP_HOOKS.touch(d.mx)}catch(x){}
  if(cur!==d.w0)try{changed(false)}catch(x){}}
function mcwDef(){try{return UI.mxCompact?46:(mxsO().w||96)}catch(e){return 96}}
function mcwSet(id,v){const t=S.tracks.find(x=>x.id===id);if(!t)return false;if(v==null)delete t.mxw;else t.mxw=Math.round(Math.max(MCW.min,Math.min(MCW.max,+v)));mcwSheet();
  try{mxFit()}catch(e){}try{mxAutoW()}catch(e){}mcwRelayout();try{changed(false)}catch(e){}return true}
document.addEventListener('pointerdown',e=>{const g=e.target&&e.target.closest&&e.target.closest('#mixWin .mx>.mcwG');if(!g||e.button!==0||!mcwOn())return;
  e.preventDefault();e.stopPropagation();mcwStart(e,g)},true);
document.addEventListener('pointermove',e=>{const d=MCW.d;if(!d||e.pointerId!==d.pid)return;d.x=e.clientX;if(!MCW.raf)MCW.raf=requestAnimationFrame(mcwFrame)},true);
document.addEventListener('pointerup',e=>{if(MCW.d&&e.pointerId===MCW.d.pid){if(MCW.raf){cancelAnimationFrame(MCW.raf);mcwFrame()}mcwEnd()}},true);
document.addEventListener('pointercancel',e=>{if(MCW.d&&e.pointerId===MCW.d.pid)mcwEnd()},true);
/* the grip's clicks never reach the strip (select, drag to move) */
for(const ev of['click','mousedown'])document.addEventListener(ev,e=>{if(e.target&&e.target.classList&&e.target.classList.contains('mcwG')){e.stopPropagation();if(ev==='mousedown')e.preventDefault()}},true);
document.addEventListener('dblclick',e=>{const g=e.target&&e.target.closest&&e.target.closest('#mixWin .mx>.mcwG');if(!g)return;e.preventDefault();e.stopPropagation();const mx=g.closest('.mx');
  if(mx&&mx.dataset.id){const t=S.tracks.find(x=>x.id===mx.dataset.id);if(t&&t.mxw){try{pushUndo()}catch(x){}mcwSet(mx.dataset.id,null)}}},true);
window.MCW_HOOKS={state:()=>({on:mcwOn(),drag:!!MCW.d,widths:(S.tracks||[]).filter(t=>mcwW(t)).map(t=>[t.id,mcwW(t)]),n:Object.assign({},MCW.n)}),set:mcwSet,sheet:mcwSheet};
/* ===== end of task MCW ===== */
