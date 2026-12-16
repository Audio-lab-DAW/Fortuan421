/* ===== task MPD (Ilja, 16 Dec 2026 05:59): the Master strip shows its picture again; the channel pan screens show their frame when silent =====
   1. The Master strip's picture (canvas.mxv, view = the one picked in the picture menu / Mixer settings, stereoscope included) was drawn into the
      shared Mixer canvas (task MXC), but the master is a sticky strip with z-index 5 and its own background, so it lay on top of that picture:
      an empty bluish box at the top of the Master. Now the master's one picture is drawn on its own canvas (the old way, fit()), above its
      background. The channel pictures stay in the shared canvas. UI.mpdOwn=false = the old way.
   2. (16 Dec, task PSL) The dome/base-line frame of the pan screens was removed again: Ilja wants only the centre line and the live dots. ===== */
{const _g=mxcG;mxcG=function(cv){if(UI.mpdOwn!==false&&cv&&cv.dataset&&cv.dataset.id==='master'){if(MXC.open){MXC.g.restore();MXC.open=false}return null}return _g.apply(this,arguments)};try{Object.defineProperty(mxcG,'name',{value:'mxcG'})}catch(e){}}
{const st=document.createElement('style');st.id='mpdCss';st.textContent='html body #mixWin.mxc .mx.master canvas.mxv{opacity:1}html body #mixWin#mixWin .mx:not(.master) .mxp[data-k="hp"]{position:relative;z-index:6;background-image:none}';document.head.appendChild(st)}
window.MPD_HOOKS={own:()=>UI.mpdOwn!==false};
/* ===== end of task MPD ===== */
