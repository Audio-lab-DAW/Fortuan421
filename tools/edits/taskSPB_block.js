/* ===== task SPB (Ilja, 8 Dec 2026, 21:48): the Spectrum overlay button leaves the Mixer's top bar and sits in the transport bar as a button of
   its own, just left of the Mixer button (a group the transport editor can move or hide, like Capture). It has its own colour (violet; the Mixer
   is the theme's blue) and both are lamps of the light engine (--lspLamp), so each one lights the other when it is on.
   Also (21:49): the Mixer button shows no level and no dB while the Map shows its level view; when the Map has no level view (or is in Hide
   mode) the level meter comes back on the Mixer button, without the dB. ===== */
{const st=document.createElement('style');st.id='spbCss';st.textContent=
  '#bSpo{--lspLamp:rgb(180,140,255)}html body #tr #bSpo.on{color:#f3ecff!important;background:linear-gradient(rgba(180,140,255,.4),rgba(180,140,255,.16))!important;'+
  'box-shadow:inset 0 0 0 1px rgba(180,140,255,.8),inset 0 0 12px rgba(180,140,255,.35)!important}#bSpo svg{width:18px;height:18px;display:block}'+
  '#mBtn{--lspLamp:rgb(var(--bl3,76,201,240))}'+
  /* the overlay is switched from the transport bar now: the Mixer's own copy stays (other code clicks it) but is not shown */
  'html body #mixWin #mxDev{display:none!important}'+
  /* the Mixer button never shows the dB; its level only while the Map does not show one */
  'html body #tr #mBtn #mBtnV#mBtnV{display:none!important}html body.lfmv:not(.cfmh) #tr #mBtn #mtr#mtr{display:none!important}'+
  /* without the dB the level bar takes its place, beside the icon, instead of a thin line under it */
  'html body:not(.lfmv) #tr #mBtn #mtr#mtr,html body.cfmh #tr #mBtn #mtr#mtr{display:block!important;position:relative!important;left:auto!important;right:auto!important;bottom:auto!important;width:76px!important;height:10px!important;align-self:center!important;margin:0 0 0 6px!important}';
 document.head.appendChild(st);
 const g=document.createElement('div');g.className='cb solo1';g.id='spogrp';g.setAttribute('role','group');g.setAttribute('aria-label','Spectrum');
 g.innerHTML='<button id="bSpo" aria-pressed="false" aria-label="Spectrum overlay" data-al="transport.spectrum" title="Spectrum: a see-through spectrum of the master (and the selected track) that floats over everything. Click again to close it."><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="2.5" y="4" width="19" height="16" rx="3" opacity=".55"/><path d="M5 16c2 0 2.5-7 5-7s2.5 5 4.5 5 2-3 4.5-3"/></svg></button>';
 const mg=document.querySelector('#tr>.mgrp'),tr=document.getElementById('tr');if(mg)mg.before(g);else if(tr)tr.appendChild(g);
 if(!TRM.some(m=>m[0]==='spo')){const mi=TRM.findIndex(m=>m[0]==='mix');TRM.splice(mi<0?TRM.length:mi,0,['spo','Spectrum',()=>[document.getElementById('spogrp')]])}
 /* a saved transport order puts a new group at the end: this one goes in front of the Mixer */
 try{const o=UI.trOrder;if(Array.isArray(o)&&o.length&&!o.includes('spo')){const k=o.indexOf('mix');o.splice(k<0?o.length:k,0,'spo')}}catch(e){}
 g.querySelector('#bSpo').onclick=()=>{const ex=SPO.list.find(o=>o.mx);if(ex)spoClose(ex);else{const t=curT(),src=['master'];if(t&&t.kind!=='master'&&S.tracks.includes(t))src.push(t.id);spoOpen('master',{src,mx:1})}spbSync()};
 /* every way the overlay opens or closes (its own ✕, its menu, the Mixer's settings) keeps the button in step */
 {const o=spoOpen,c=spoClose;spoOpen=function(){const r=o.apply(this,arguments);spbSync();return r};spoClose=function(){const r=c.apply(this,arguments);spbSync();return r}}}
function spbSync(){const on=typeof SPO!=='undefined'&&SPO.list.some(o=>o.mx),b=document.getElementById('bSpo'),m=document.getElementById('mxDev');
 if(b&&b.classList.contains('on')!==on){b.classList.toggle('on',on);b.setAttribute('aria-pressed',String(on))}if(m)m.classList.toggle('on',on)}
/* ===== end task SPB ===== */
