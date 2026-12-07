/* ===== v0.000 (task UP23, lane U via task API, polish pass round 6, area 3: the mixer).
   Found at 2194x1139 at 1.75x (taskUP_3, Light, compact): the stereo-field canvases behind the pans (.w9pf) are made at the browser's
   default 300 x 150 px and keep that size until the first pan picture is drawn (at rest nothing is drawn). In the compact mixer, where
   the master scrolls with the channels (live fix: off by default), they reached 114 px past the master, so scrolling to the end showed
   an empty gap after it. An undrawn field canvas now takes no room; once drawn it has its own size (w9PanGeo sets style.width). Override
   only, lane W9's code is unchanged. */
{const st=document.createElement('style');st.id='upCss23';st.textContent=
'#mixWin canvas.w9pf:not([style*="width"]){width:0!important;height:0!important}';
document.head.appendChild(st)}
/* ===== end of task UP23 ===== */
