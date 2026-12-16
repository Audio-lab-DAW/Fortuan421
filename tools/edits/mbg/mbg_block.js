/* ===== task MBG (Ilja, 16 Dec 2026 06:24): bigger Master picture, packed Master bottom =====
   The Master's picture (stereoscope etc.) is the flex:1 box between the name and the fader; the fader keeps its size (--fh from mxFit, unchanged).
   The rows under the fader (Guard, Fit to headroom, VCA/Snapshots/Routing, Mono/Dim/L-R/Loss, A/B) are packed tighter (gap 5 to 2, no row
   margins, buttons 16 px, A/B 4 px closer), so the freed height goes to the picture (about 43 px at 100 %). Pure CSS, nothing per frame.
   UI.mbgX=false = the old spacing. ===== */
if(UI.mbgX!==false){const st=document.createElement('style');st.id='mbgCss';
 st.textContent='html body #mixWin#mixWin .mx.master{gap:2px!important}'+
 'html body #mixWin#mixWin .mx.master>.mdhg{margin:0!important}'+
 'html body #mixWin#mixWin .mx.master>.fhrow{margin:0!important;gap:2px!important}'+
 'html body #mixWin#mixWin .mx.master>.fhrow button{height:16px!important}'+
 'html body #mixWin#mixWin .mx.master .mxb .abx2{margin-top:2px!important}';
 document.head.appendChild(st)}
/* ===== end of task MBG ===== */
