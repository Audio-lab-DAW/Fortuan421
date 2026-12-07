/* ===== v0.000 (task UP24, lane U via task API, polish pass round 8, area 1: Performance).
   Found at 2194x1139 at 1.75x (taskUP_17, dark and Light): task PR2's recording length picker (.pr2c select, 15 to 120 s) beside
   'Record 60 seconds' in the Performance window kept the page's navy ink (27,35,64) on the dark glass face its neighbours use,
   so the chosen length could not be read (an empty dark box). It now takes the neighbouring buttons' ink. Override only, lane
   PR2's code is unchanged. */
{const st=document.createElement('style');st.id='upCss24';st.textContent=
'#ufPerf .pr2c select{color:#dcdee6}#ufPerf .pr2c select option{color:#1b2340;background:#fff}';
document.head.appendChild(st)}
/* ===== end of task UP24 ===== */
