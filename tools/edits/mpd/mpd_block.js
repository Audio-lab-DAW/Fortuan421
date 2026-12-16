/* ===== task MPD (Ilja, 16 Dec 2026 05:59): the Master strip shows its picture again; the channel pan screens show their frame when silent =====
   1. The Master strip's picture (canvas.mxv, view = the one picked in the picture menu / Mixer settings, stereoscope included) was drawn into the
      shared Mixer canvas (task MXC), but the master is a sticky strip with z-index 5 and its own background, so it lay on top of that picture:
      an empty bluish box at the top of the Master. Now the master's one picture is drawn on its own canvas (the old way, fit()), above its
      background. The channel pictures stay in the shared canvas. UI.mpdOwn=false = the old way.
   2. A Mixer pan screen is black while nothing plays (the stereoscope only draws dots while sound runs). Its frame (a faint dome and base line,
      the same shape the stereoscope draws) is now the screen's CSS background, drawn once by the browser; the moving picture covers it while playing.
      UI.mpdFrame=false = plain black. Nothing runs per frame. ===== */
{const _g=mxcG;mxcG=function(cv){if(UI.mpdOwn!==false&&cv&&cv.dataset&&cv.dataset.id==='master'){if(MXC.open){MXC.g.restore();MXC.open=false}return null}return _g.apply(this,arguments)};try{Object.defineProperty(mxcG,'name',{value:'mxcG'})}catch(e){}}
{const fr='url("data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 30" preserveAspectRatio="none"><g fill="none" stroke="#cdd6eb" stroke-opacity=".32" stroke-width="1" vector-effect="non-scaling-stroke"><path vector-effect="non-scaling-stroke" d="M3 28 A47 25 0 0 1 97 28"/><path vector-effect="non-scaling-stroke" d="M26 28 A24 13 0 0 1 74 28" stroke-opacity=".18"/><path vector-effect="non-scaling-stroke" d="M2 28.5H98"/></g></svg>')+'")';
 const st=document.createElement('style');st.id='mpdCss';
 st.textContent='html body #mixWin.mxc .mx.master canvas.mxv{opacity:1}'+(UI.mpdFrame===false?'':'html body #mixWin#mixWin .mx:not(.master) .mxp[data-k="hp"]{background-image:'+fr+';background-size:100% 100%;background-repeat:no-repeat}');document.head.appendChild(st)}
window.MPD_HOOKS={own:()=>UI.mpdOwn!==false};
/* ===== end of task MPD ===== */
