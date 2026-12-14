/* ===== task LVA (Ilja, 14 Dec 2026, 06:09): the LIVE button sits next to the Mixer (right of Spectrum and Push), and the assistant button is quiet =====
   LIVE had no place in the bar's order, so it landed between the Fortuan mark and the assistant and stood in the way of the mark's light.
   It now takes the Mixer group's place minus one (the same place as the Push group, which comes first in the page), set when the bar is
   fitted (trFit: on start, resize, or when a button appears), never per frame.
   The assistant button: no bright box and no lilac icon at rest, a faint key in the bar's own tone with a grey icon. It is still a button of
   the light engine's transport room, so the light of the Fortuan mark (and of any lamp near it) draws its edge; open, it glows softly and
   is a lamp itself (button.on). The mark's sun is a very small lamp, so its light died before the next button: it asks the engine for a
   longer throw (data-lsp-far, a small engine hook) and now lands on the assistant button's edge. Nothing of its own: no loop, timer, canvas, shadow or light layer. */
function lvaOrd(){const b=document.getElementById('lvmB'),m=document.querySelector('#tr>.mgrp:not(#p1pG)');if(!b||!m)return;const o=String((+m.style.order||0)-1);
  if(b.style.order!==o){b.style.order=o;b.dataset.tm='mix';try{window.LSP_HOOKS&&LSP_HOOKS.touch()}catch(e){}}}
{const _f=trFit;trFit=function(){try{lvaOrd()}catch(e){}return _f.apply(this,arguments)};
 const st=document.createElement('style');st.id='lvaCss';st.textContent=
  '#tr #bAI{background:linear-gradient(rgba(255,255,255,.035),rgba(255,255,255,.01))!important;border-color:rgba(0,0,0,.3)!important;color:#7c8190!important}'+
  '#tr #bAI .ti{width:17px;height:17px}'+
  '#tr #bAI:hover{color:#c6cad6!important;background:linear-gradient(rgba(255,255,255,.07),rgba(255,255,255,.025))!important}'+
  '#tr #bAI.on{background:linear-gradient(rgba(150,160,255,.2),rgba(150,160,255,.1))!important;border-color:rgba(150,160,255,.32)!important;color:#c9cfff!important;--lspLamp:rgb(150,160,255)}'+
  '#tr #lvmB{margin:0 2px 0 4px}';
 document.head.appendChild(st);try{const lg=document.getElementById('bLogo');if(lg)lg.dataset.lspFar='3'}catch(e){}try{lvaOrd();trFitSoon()}catch(e){}}
/* ===== end task LVA ===== */
