/* ---- v0.7xx (task PW 12): an audio engine restart no longer keeps the web engine awake. restartAudio (Auto buffer, Settings, the
   watchdog) builds a new AudioContext; with 421Thalamus on, the new one then ran 12 s and more rendering silence: the Ducker-style
   'side' devices start their LFO (an oscillator plus a constant source, from a timer set while mkFxNode builds them) and PW 9 took
   those for sounds the page plays (30 s awake, 'sound'; Fractals has three); restartAudio's own stop() counted as a click (PW 9's
   5 s hold); while playing, its start() opened the 0.6 s 'count' window plus the 3 s 'woken' hold; and a context resting at the
   restart stayed marked as resting on the closed context, so parameter times on the new one were mapped against the old clock.
   Now: timers a device build sets on the live context run as the graph's own work (PWZ.ins, as PW 7's slpTick: started on the
   audio clock, not watched as page sounds), a resting context is woken (no hold) before the restart, the restart leaves PW 9's last
   click time as it was, and a restart while playing (no count-in) drops the 'count' window like PW 10's Play. pwcWhy() decides on
   the next tick as always. 421Thalamus off or UI.pwRestart===false: as before. pwStat().restarts counts them. ---- */
const PWRS={n:0,timers:0};
function pwrsOn(){return UI.pwRestart!==false&&pwOn()}
{const _mk=mkFxNode;mkFxNode=function(c,type){if(!c||c!==ctx||!pwrsOn())return _mk.apply(this,arguments);const st=window.setTimeout;
  window.setTimeout=function(f,ms,...a){if(typeof f!=='function')return st.call(window,f,ms,...a);PWRS.timers++;
    return st.call(window,function(){PWZ.ins++;try{return f.apply(this,arguments)}finally{PWZ.ins--}},ms,...a)};
  try{return _mk.apply(this,arguments)}finally{window.setTimeout=st}}}
{const _ra=restartAudio;restartAudio=function(){if(!pwrsOn())return _ra.apply(this,arguments);PWRS.n++;const act=PWI.act;
  if(PWZ.on){pwWake('restart');PWZ.wakeAt=-1e9}
  try{return _ra.apply(this,arguments)}finally{PWI.act=act;if(play.on&&!play.counting&&!UI.countIn)PWZ.p1=-1}}}
{const _ps=pwStat;pwStat=function(){const r=_ps.apply(this,arguments);try{r.restarts=PWRS.n}catch(e){}return r};PW_HOOKS.stat=pwStat}
PW_HOOKS.restart=()=>({restarts:PWRS.n,timers:PWRS.timers});
/* ---- end task PW 12 ---- */
