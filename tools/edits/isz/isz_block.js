/* ===== task ISZ (Ilja, 14 Dec 2026): the Interface size slider in Settings > Look > Theme, redesigned =====
   Ilja: the label and the COMPUTER mark were not lined up, the mark is not needed; three numbers (75 %, 200 %, the value) so you
   did not know where to look; the slider was too bright. Now: label, a sunk-in groove with a quiet fill and faint steps at
   100/125/150/175 %, a small matte knob, and ONE number (the size you have). Only CSS plus one style variable written on input
   (the fill length); no loop, no timer, nothing per frame. When the size is applied is unchanged. UI.iszX=false = the old look. */
const ISZ={
 on:()=>UI.iszX!==false,
 fill(){const i=document.getElementById('setScale');if(!i)return;const mn=+i.min||75,mx=+i.max||200,p=Math.max(0,Math.min(1,((+i.value||100)-mn)/(mx-mn)));
  /* the knob is 16px: the fill ends under its middle */const v='calc('+(p*100).toFixed(2)+'% - '+(p*16).toFixed(1)+'px + 8px)';if(i.style.getPropertyValue('--iszp')!==v)i.style.setProperty('--iszp',v)},
 init(){document.documentElement.classList.toggle('isz',ISZ.on());if(!ISZ.on())return;const i=document.getElementById('setScale');if(!i)return;
  i.removeAttribute('list');i.addEventListener('input',ISZ.fill);ISZ.fill()}};
try{const _sl=syncLook;syncLook=function(){const r=_sl.apply(this,arguments);try{if(ISZ.on())ISZ.fill()}catch(e){}return r}}catch(e){}
try{ISZ.init()}catch(e){console.error('ISZ',e)}
/* ===== end task ISZ ===== */
