/* ===== task PTB (Ilja, 13 Dec 2026): the piano roll's top bar, regrouped and redrawn =====
   Ilja: "All the buttons on top, redesign them, rearrange them in a more grouped [way] so it's easy to see which is which ...
   improve the icons ... have the light engine integrated into the buttons." And: "you should be able to turn off the sound
   when you press a note or draw a note."
   What this does (ids, classes and every handler of the old bar stay; elements are only moved and restyled):
   - six groups, most used first, each a sunk-in tray with a small legend: Tools, Grid, Timing, Notes, Create, View.
     Raised key = something you press; sunk-in screen = a value you pick (snap, scale, chord, live amount, lane).
   - one icon set (16 px grid, one line weight); a group has one accent colour, a button that is on is a lit lamp.
   - light engine: the bar is a room (LSP_HOOKS.room), lit keys light their neighbours. No own light, loop or timer.
   - #ptbSnd: the click/draw note sound on or off (UI.ptbSnd=false = silent; the piano keys at the left always sound).
   Off switch: UI.ptbX=false (old bar after a reload). PTB_HOOKS.info(). */
const PTB={on:UI.ptbX!==false,pe:false,x:0,lsp:false,
  G:[['tools','Tools',['prTools']],['grid','Grid',['prSnapL','prScaleL','prLock','prChordL']],['time','Timing',['prQz','prQl','prFeel']],['notes','Notes',['prFx','prNp','prNx']],['make','Create',['prGen','prVc']],['view','View',['prGhost','ptbSnd']]]};
{const S=d=>'<svg viewBox="0 0 16 16" width="16" height="16" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true" data-ptb="1">'+d+'</svg>',p=(d,x)=>'<path d="'+d+'"'+(x||'')+'/>',F=' fill="currentColor" stroke="none"',r=(x,y,w,h,q,f)=>'<rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+q+'"'+(f?F:'')+'/>',c=(x,y,q)=>'<circle cx="'+x+'" cy="'+y+'" r="'+q+'"'+F+'/>';
 PTB.I={prSnapL:p('M4 2.5v6a4 4 0 0 0 8 0v-6H9.4v6a1.4 1.4 0 0 1-2.800 0v-6zM4 5.200h2.600M9.400 5.200H12'),
  prScaleL:p('M2.500 13.500h2.800v-3h2.800v-3h2.800v-3h2.600'),
  prLock:r(3.5,7,9,6.5,1.3)+p('M5.500 7V5a2.500 2.500 0 0 1 5 0v2'),
  prChordL:r(3,2.4,10,2.7,.9,1)+r(3,6.65,10,2.7,.9,1)+r(3,10.9,10,2.7,.9,1),
  prQz:p('M3 2.500v11M8 2.500v11M13 2.500v11',' opacity=".5"')+r(3,6,5,4,1,1),
  prFeel:p('M2 9.500c1.300-5.500 2.900-5.500 4.200 0s2.700 3.300 3.600-.800 2.300-3.200 4.200-.700'),
  prNp:r(2.5,2.5,11,11,2.6)+c(5.6,5.6,.95)+c(8,8,.95)+c(10.4,10.4,.95),
  prNx:r(1.8,10,4.4,2.7,.8,1)+r(9.8,3.3,4.4,2.7,.8,1)+p('M6.200 11.300c2.600 0 1-6.600 3.600-6.600'),
  prGen:p('M7.200 2.500l1.300 3.300 3.300 1.300-3.300 1.300-1.300 3.300-1.300-3.300-3.300-1.300 3.300-1.300zM12.300 10.300v3.200M10.700 11.900h3.200'),
  prVc:r(6,2,4,7.6,2)+p('M3.800 7.600a4.200 4.200 0 0 0 8.400 0M8 11.800v2.200M5.800 14h4.400'),
  prGhost:p('M2.800 14V7.200a5.200 5.200 0 0 1 10.400 0V14l-1.700-1.500L9.700 14 8 12.500 6.300 14l-1.800-1.500z')+c(6.1,7.4,1)+c(9.9,7.4,1),
  ptbSnd:c(4.3,11.9,1.7)+p('M6 11.900V3.900l4.300-1.100v2.500')+p('M11.600 7.600a2.600 2.600 0 0 1 0 3.400M13.300 6.100a5 5 0 0 1 0 6.400',' class="w"')+p('M2.500 2.500l11 11',' class="x"'),
  timing:'<circle cx="8" cy="8" r="5.6"/>'+p('M8 4.900V8l2.100 1.400'),
  length:p('M2.500 4v8M13.500 4v8M5.300 8h5.400M7 6.300L5.300 8 7 9.700M9 6.300L10.700 8 9 9.700'),
  shape:r(1.8,10.4,4,2.7,.8,1)+r(6,6.65,4,2.7,.8,1)+r(10.2,2.9,4,2.7,.8,1),
  scrub:p('M3 10.500V8a5 5 0 0 1 10 0v2.500')+r(2.3,9.6,2.7,4.1,1)+r(11,9.6,2.7,4.1,1)};
 for(const k in PTB.I)PTB.I[k]=S(PTB.I[k])}
function ptbIcons(){const I=PTB.I,set=(el,h)=>{if(!el)return;const o=el.querySelector(':scope>svg');if(o&&o.dataset.ptb)return;if(o)o.outerHTML=h;else el.insertAdjacentHTML('afterbegin',h)};
  for(const id of['prSnapL','prScaleL','prLock','prChordL','prQz','prFeel','prNp','prNx','prGen','prVc','prGhost','ptbSnd'])set(document.getElementById(id),I[id]);
  for(const k of['timing','length','shape'])set(document.querySelector('#prFx [data-fm="'+k+'"]'),I[k]);
  set(document.querySelector('#prTools [data-tool="scrub"]'),I.scrub)}
function ptbSndSync(){const b=document.getElementById('ptbSnd');if(!b)return;const on=UI.ptbSnd!==false;b.classList.toggle('on',on);b.setAttribute('aria-pressed',on?'true':'false');
  b.title=on?'Note sound is on: you hear a note when you click or draw it. Click to work silently.':'Note sound is off: clicking and drawing notes is silent. Click to hear them again.'}
function ptbSync(){if(!PTB.on)return;const el=document.getElementById('pr'),bar=el&&el.querySelector(':scope>.prbar');if(!bar)return;el.classList.add('ptb');
  if(!document.getElementById('ptbSnd')){const b=document.createElement('button');b.id='ptbSnd';b.className='prsel';b.type='button';b.setAttribute('aria-label','Note sound');b.innerHTML='<span>Sound</span>';
    b.onclick=()=>{UI.ptbSnd=UI.ptbSnd===false;saveUI();ptbSndSync();if(UI.ptbSnd===false)try{prevOff(true)}catch(e){}if(window.LSP_HOOKS)LSP_HOOKS.touch()};bar.appendChild(b)}
  const sp=bar.querySelector(':scope>.sp'),lane=document.getElementById('prLane'),ref=lane&&lane.parentElement===bar?lane:sp;
  for(const [k,name,ids] of PTB.G){let g=bar.querySelector(':scope>.ptbG[data-g="'+k+'"]');
    if(!g){g=document.createElement('div');g.className='ptbG';g.dataset.g=k;g.innerHTML='<i class="ptbL">'+name+'</i><div class="ptbR"></div>';bar.insertBefore(g,ref||null)}
    const row=g.lastChild;let prev=null;for(const id of ids){const e=document.getElementById(id);if(!e)continue;if(e.parentElement!==row||e.previousElementSibling!==prev)row.insertBefore(e,prev?prev.nextSibling:row.firstChild);prev=e}}
  ptbIcons();ptbSndSync();
  if(!PTB.lsp&&window.LSP_HOOKS&&LSP_HOOKS.room){PTB.lsp=true;try{LSP_HOOKS.relief('#pr.ptb>.prbar .prsel:has(select),#pr.ptb>.prbar #prQl,#pr.ptb>.prbar #prLane',-1.5);LSP_HOOKS.relief('#pr.ptb>.prbar select,#pr.ptb>.prbar input',0);
    LSP_HOOKS.room({sel:'#pr.ptb>.prbar',lit:'#pr.ptb>.prbar #prTools>button.on,#pr.ptb>.prbar #prQz.on,#pr.ptb>.prbar #prQz.qltRec,#pr.ptb>.prbar #prLock.on'/* task QLT 3 (Ilja, 13 Dec 09:45): only the tools, Quantize (open or recording quantized) and Scale lock shine, softly (data-lsp-pow) */,own:true,matte:true})}catch(e){}}}
if(PTB.on){
  /* the note sound switch: only what the pointer does on the notes (right of the piano keys) goes silent */
  const pin=e=>{if(e.target&&e.target.id==='prc'){PTB.pe=true;PTB.x=e.offsetX/(typeof ZOOM==='number'&&ZOOM||1)}},pout=()=>{PTB.pe=false};
  for(const ty of['pointerdown','pointermove','pointerup']){document.addEventListener(ty,pin,true);document.addEventListener(ty,pout)}
  const _ps=prevSet;prevSet=function(t,ps){if(UI.ptbSnd===false&&PTB.pe&&PTB.x>=KEYW&&ps&&ps.length)return _ps.call(this,t,[]);return _ps.apply(this,arguments)};
  const _pa=prAll;prAll=function(){try{ptbSync()}catch(e){console.warn(e)}return _pa.apply(this,arguments)};
  const _st=setPRTool;setPRTool=function(){const r=_st.apply(this,arguments);if(window.LSP_HOOKS)LSP_HOOKS.touch();return r};
  try{ptbSync()}catch(e){console.warn(e)}}
window.PTB_HOOKS={info:()=>({on:PTB.on,sound:UI.ptbSnd!==false,groups:PTB.G.map(g=>g[0]+':'+g[2].filter(id=>document.getElementById(id)).length)}),sync:ptbSync};
/* ===== end task PTB ===== */
