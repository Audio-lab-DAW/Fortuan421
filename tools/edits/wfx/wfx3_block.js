/* task WFX stage 3 (Ilja 15 Dec 2026: "Make markers on all" easier to click, Find hits live): the bar gets "Markers on hits" (a marker on every
   hit Find hits shows, same as the button in its panel) and Find hits shows the sensitivity it uses ("Find hits · 50%"), updated live
   while the slider moves. Look only, joins the bar's own paint. */
function wfxHitsLabel(c){return 'Find hits · '+Math.round(wzSens(c)*100)+'%'}
{const _bp=wzBarPaint;wzBarPaint=function(){const r=_bp.apply(this,arguments);const b=WZ.bar,c=WZ.c;if(!b||!c||UI.wfxX===false)return r;const h=b.querySelector('[data-wz="hits"]');if(!h)return r;
  const t=wfxHitsLabel(c);if(h.textContent!==t)h.textContent=t;h.title='Show the hits and set how many count (Quantize and Markers on hits use the same ones)';
  if(!b.querySelector('[data-wz="mk"]')){const el=document.createElement('button');el.type='button';el.dataset.wz='mk';el.textContent='Markers on hits';el.title='Put a warp marker on every hit Find hits shows';h.after(el)}return r}}
{const _hc=wzHpCount;wzHpCount=function(){const r=_hc.apply(this,arguments);const b=WZ.bar,c=WZ.c;if(b&&c&&UI.wfxX!==false){const h=b.querySelector('[data-wz="hits"]'),t=wfxHitsLabel(c);if(h&&h.textContent!==t)h.textContent=t}return r}}
{const _a=wzBarAct;wzBarAct=function(id){const c=WZ.c;if(id==='mk'&&c){const L=wzSug(c);if(!L){wrpOns(c);toast('The hits of this clip are still being found. Try again in a moment.');return}if(!c.warp||!c.warp.on)warpToggle(c);const n=wzAddHits(c,L);toast(n?n+' markers added on the hits Find hits shows ('+Math.round(wzSens(c)*100)+'%). Undo with ⌘Z.':'Every hit already has a marker.');dirty=true;return}return _a.apply(this,arguments)}}
