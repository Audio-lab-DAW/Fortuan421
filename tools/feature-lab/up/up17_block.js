/* ===== v0.000 (task UP17, lane U, polish pass round 3, area 1: the transport bar, the top bar, the Settings mark and the Performance screen).
   Found at 2194x1139 at 1.75x, dark and Light (the checks of taskUP_1 and taskUP_9 still pass; the Settings mark, the playhead
   time flag, the clock, tempo and the level and CPU boxes read clean):
   - Performance screen: until the screen's refresh rate is measured (the first seconds after opening, or while the page rests and
     draws nothing), "Frames" read "7 of ? fps" and the copied report "Screen: 7 of ? fps". It now reads "7 fps" until the rate is
     known, then "7 of 240 fps" as before. */
function upFpsTx(s){return typeof s==='string'?s.replace(/ of \? fps/g,' fps'):s}
{const f0=ufpFill;ufpFill=function(){const r=f0.apply(this,arguments);try{const e=document.getElementById('ufpE');if(e)for(const i of e.querySelectorAll('i'))if(i.textContent.includes(' of ? fps'))i.textContent=upFpsTx(i.textContent)}catch(x){}return r};
 const r0=ufpReportText;ufpReportText=function(){return upFpsTx(r0.apply(this,arguments))};
 try{if(window.UF_HOOKS&&UF_HOOKS.perf&&UF_HOOKS.perf.report===r0)UF_HOOKS.perf.report=ufpReportText}catch(x){}}
/* ===== end of task UP17 ===== */
