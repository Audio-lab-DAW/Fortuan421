/* ===== task MLW (Ilja 16 Dec 2026 23:36): sunk-in fader wells in Level meters view, no empty channels while scrolling the Mixer =====
   1. In the Level meters view the picture already shows the meters, so each strip hid its whole meter column next to the fader (.fm),
      and with it the sunk-in well the fader slides in: the fader looked flat. Now the well stays in every view; only its level bars
      and peak marks are left out in that view (no meter is drawn twice, the GPU meter canvas skips bars that are not shown).
   1b. Found on the way: the GPU meter canvas (task GMC) is a sibling of the channel row and only got position:absolute once it had bars
      to draw. With no bars (Level meters view) it stayed in the row's flow and squeezed the channel row to a part of the Mixer: the rest
      of the window stayed empty. It is now always out of the flow.
   2. Scrolling the Mixer sideways sometimes showed an empty channel or an empty picture for a moment (or until the next change while
      stopped). Two causes:
      a) Off-screen strips sleep (task MXO) and woke only one strip before they scroll in. A quick scroll (the trackpad scrolls on the
         compositor, ahead of the page) brought in strips that were still asleep. Now strips wake well ahead: at least 4 strips or a
         third of the visible width on each side. Strips further away still sleep.
      b) A picture that scrolls in was drawn only after the browser's visibility observer reported it, one or two frames later; the
         forced redraw after a scroll could be used up by then, so while stopped a picture could stay empty. Now the scroll itself marks
         the pictures that are inside the shared picture canvas as visible (from the places already measured, no layout read) and keeps
         the forced redraw for a few more frames.
   UI.mlwX=false = all off; UI.mlwWell / UI.mlwWake / UI.mlwVis = each part. Counters: MLW_HOOKS.n. */
const MLW={n:{vis:0,force:0}};
function mlwOn(k){return UI.mlwX!==false&&(!k||UI['mlw'+k]!==false)}
{const st=document.createElement('style');st.id='mlwCss';
  st.textContent='html body #mixWin canvas.gmcMx{position:absolute;pointer-events:none}html body #mixWin:not(.mlwOff) .mxs .mx.nobgm .fm{display:flex}html body #mixWin:not(.mlwOff) .mxs .mx.nobgm .fm>u,html body #mixWin:not(.mlwOff) .mxs .mx.nobgm .fm>s{display:none!important}';
  document.head.appendChild(st)}
function mlwWell(){const w=document.getElementById('mixWin');if(w)w.classList.toggle('mlwOff',!mlwOn('Well'))}
/* 2a: wake margin for task MXO's sleeping strips (pw = one strip, vw = visible width) */
function mlwMg(pw,vw){if(!mlwOn('Wake'))return pw;return Math.max(4*pw,(vw||0)/3)}
/* 2b: pictures inside the shared canvas after a scroll count as visible at once */
function mlwVis(ms){if(!mlwOn('Vis')||!MXC.ok||MXC.ms!==ms||!MXC.cv||typeof MXV==='undefined'||!MXV)return;const c=MXC.cv,dx=(MXC.sl-ms.scrollLeft)*MXC.ks,Z=ZOOM||1,k=MXC.k;
  for(const cv of MXV){if(cv._mxfS)continue;const R=MXC.r.get(cv);if(!R)continue;const x=R.x+(R.pin?0:dx),wd=R.w*Z*k;if(x+wd>0&&x<c.width&&CVIS.get(cv)===false){CVIS.set(cv,true);MLW.n.vis++}}
  if(MXC.force<4){MXC.force=4;MLW.n.force++}}
{const _s=mcfScroll;mcfScroll=function(ms){const r=_s.apply(this,arguments);if(r)try{mlwVis(ms)}catch(e){console.error('task MLW',e)}return r};if(window.mcfScroll===_s)window.mcfScroll=mcfScroll}
{const _r=renderMixer;renderMixer=function(){const r=_r.apply(this,arguments);try{mlwWell()}catch(e){}return r};if(window.renderMixer===_r)window.renderMixer=renderMixer}
window.MLW_HOOKS={n:MLW.n,well:mlwWell,vis:mlwVis};
/* ===== end of task MLW ===== */
