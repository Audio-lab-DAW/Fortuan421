/* ---- v0.7xx (task PW 8): a looped playback no longer wakes the web engine at every loop pass. pwcWhy's 'count' (the count-in and the
   first 0.6 s after Play) compared the audio clock with play.t0, which every loop pass moves ahead to the loop start's time: so for
   0.6 s after each pass the web engine counted as 'counting', woke and stayed awake 3 s (PW 2c's 'woken' hold). Fractals, an 8-bar loop,
   20 s with the stand-in 421Thalamus: 4 wakes, resting 29 % of the time. Now 'count' holds only within the pass Play started (PWZ.p1,
   play.pass stamped by this start() wrapper). 421Thalamus off: nothing changes. ---- */
{const _st=start;start=function(){try{return _st.apply(this,arguments)}finally{PWZ.p1=play.pass}}}
PW_HOOKS.passAtPlay=()=>PWZ.p1;
/* ---- end task PW 8 ---- */
