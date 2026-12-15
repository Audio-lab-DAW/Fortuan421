/* task WFX stage 10 (Ilja 15 Dec 2026, 23:08): ONE button "Find Hit Markers". Pressing it puts markers on the hits, glows, reads
   "Find hits · NN%" and opens the Sensitivity slider right under it, as part of the bar; the slider moves the markers live (hand-moved
   ones stay); Apply as usual. Pressing it again closes the slider. Replaces the split Find hits | Markers on hits button of v1.587. */
{const _p=wzBarPaint;wzBarPaint=function(){const r=_p.apply(this,arguments);try{const b=WZ.bar,c=WZ.c;if(!b||!c||UI.wfxX===false)return r;
  const m=b.querySelector('[data-wz="mk"]'),h=b.querySelector('[data-wz="hits"]');if(m)m.remove();if(h&&h.parentNode&&h.parentNode.classList&&h.parentNode.classList.contains('wfxSp')){const s=h.parentNode;s.before(h);s.remove()}
  if(h)wfxHitsBtn(h,c)}catch(e){console.error('Fortuan warp bar',e)}return r}}
function wfxHpOn(){return !!(WZ.hp&&!WZ.hp.hidden)}
function wfxHitsBtn(h,c){const on=wfxHpOn(),t=on?wfxHitsLabel(c):'Find Hit Markers';if(h.textContent!==t)h.textContent=t;h.classList.toggle('wfxGlow',on);h.title=on?'Set the Sensitivity below: the markers follow it. Click again to close.':'Put a warp marker on every hit and open the Sensitivity slider'}
{const _hc=wzHpCount;wzHpCount=function(){const r=_hc.apply(this,arguments);try{const h=WZ.bar&&WZ.bar.querySelector('[data-wz="hits"]');if(h&&WZ.c)wfxHitsBtn(h,WZ.c)}catch(e){}return r}}
{const _a=wzBarAct;wzBarAct=function(id,el){const c=WZ.c;if(id==='hits'&&c&&UI.wfxX!==false){if(wfxHpOn()){wzHpClose();WZ.bk='';wzBarPaint();return}
  if(!(c.warp&&c.warp.hf&&c.warp.pts.some(q=>q.hf)))_a.call(this,'mk',el);wzHpOpen(c);if(WZ.c&&WZ.c.warp)WFX.hfs.set(WZ.c.id,wzSens(WZ.c));WZ.bk='';wzBarPaint();wzBarPlace();return}return _a.apply(this,arguments)}}
{const _c=wzHpClose;wzHpClose=function(){const r=_c.apply(this,arguments);try{const h=WZ.bar&&WZ.bar.querySelector('[data-wz="hits"]');if(h&&WZ.c)wfxHitsBtn(h,WZ.c)}catch(e){}return r}}
/* the slider hangs from the bottom of the bar, right under the button */
{const _bp=wzBarPlace;wzBarPlace=function(){const r=_bp.apply(this,arguments);try{const b=WZ.bar,P=WZ.hp,h=b&&b.querySelector('[data-wz="hits"]');if(UI.wfxX===false||!P||P.hidden||!h||b.hidden)return r;
  const br=b.getBoundingClientRect(),hr=h.getBoundingClientRect(),s=br.width/(b.offsetWidth||1)||1,x=(parseFloat(b.style.left)||0)+(hr.left-br.left)/s,y=(parseFloat(b.style.top)||0)+b.offsetHeight-1,k=Math.round(x)+'|'+Math.round(y);
  P.classList.add('wfxHang');if(P.dataset.k!==k){P.dataset.k=k;P.style.left=x+'px';P.style.top=y+'px'}}catch(e){}return r}}
{const st=document.createElement('style');st.textContent='#wzBar button[data-wz=hits].wfxGlow{color:#ffe39a;border-color:rgba(255,211,90,.75);background:rgba(255,211,90,.16);box-shadow:0 0 9px rgba(255,211,90,.45)}#wzHits.wfxHang{border-radius:0 0 12px 12px;border-top-color:rgba(255,211,90,.45);padding:6px 10px;gap:8px;flex-wrap:nowrap;max-width:none}#wzHits.wfxHang input{width:150px}#wzHits.wfxHang .n{min-width:0}';document.head.appendChild(st)}
