/* ===== v0.000 (task UP21, lane U via task API, polish pass round 5, area 2: headers, arrangement, clips).
   Found at 2194x1139 at 1.75x: keyboard focus on a header below the visible rows scrolled the header column by itself (1353 px) while the
   lanes stayed put, so headers and lanes no longer matched (taskUP_18). UP18's guard (upHdrScroll) listened on #hdrclip once at load,
   when that element was not there yet; it now listens on the document (capture), so it works whenever #hdrclip exists or is rebuilt.
   Headers, clips and the arrangement otherwise clean, dark and Light (taskUP_2, taskUP_10). */
document.addEventListener('scroll',e=>{const t=e.target;if(t&&t.id==='hdrclip'&&typeof upHdrScroll==='function')upHdrScroll()},{capture:true,passive:true});
/* ===== end of task UP21 ===== */
