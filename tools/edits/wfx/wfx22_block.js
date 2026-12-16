/* task WFX stage 22 (Ilja 16 Dec 2026, 01:36): "Once you change the hit markers, it should still show the percentage even though it's not selected, to show
   that the hit markers are on without it being yellow ... That only is when you press it and you're actually changing the sensitivity bar."
   The button reads "Hit markers · 55%" while the clip has slider markers, unlit; lit (yellow) only while the Sensitivity slider is open.
   Press when closed = open the slider; press when open = hit markers off (as before). ✕ on the slider just closes it. Off: UI.wfxX=false. */
function wfxHitsSet(c){const w=c&&c.warp;return !!(w&&w.on&&w.hf&&((Array.isArray(w.hfb)&&w.hfb.length)||w.pts.some(q=>q.hf)))}
wfxHitsBtn=function(h,c){const on=wfxHpOn(),t=on||wfxHitsSet(c)?wfxHitsLabel(c):'Find Hit Markers';if(h.textContent!==t)h.textContent=t;h.classList.toggle('wfxGlow',on);
  h.title=on?'Set the Sensitivity below: the markers follow it. Click again to turn hit markers off.':wfxHitsSet(c)?'Hit markers are on. Click to change the Sensitivity.':'Put a warp marker on every hit and open the Sensitivity slider'};
{const _p=wzBarPaint;wzBarPaint=function(){const r=_p.apply(this,arguments);try{const b=WZ.bar,c=WZ.c;if(b&&c&&UI.wfxX!==false){const h=b.querySelector('[data-wz="hits"]');if(h)wfxHitsBtn(h,c)}}catch(e){}return r}}
