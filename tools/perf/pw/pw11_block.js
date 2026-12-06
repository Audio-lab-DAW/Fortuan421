/* ---- v0.7xx (task PW 11): Stop no longer wakes a resting web engine. While 421Thalamus played, the web AudioContext rested
   (PW 2c); Stop woke it (PW 2c's stop wrapper, pwWake('stop')) and PW 9's 5 s hold after Stop (and after the click or key that
   stopped) kept it running about 5 s for every Stop, rendering silence: 421Thalamus plays the song, so the web engine has no tails
   to finish. Now a Stop made while it rests, with 421Thalamus on, keeps it resting and starts no hold: what stopped is cleared as
   before (voices, notes, instruments: on a suspended context), and pwcWhy() decides on the next tick as always (a held key, a sound
   the page started, an armed audio track... wake it). A click or key afterwards wakes it at once (PW 9), Play as in PW 10.
   Recording, the web engine running, UI.pwStop===false or 421Thalamus off: as before. pwStat().stopQuiet counts the quiet Stops.
   Also: after the audio engine is restarted (restartAudio: Auto buffer, Settings), PWZ.c kept the old context, so pwcWhy() said
   'ctx' for ever and the web engine never rested again; once awake, the old context is let go (PWST.drop counts it). ---- */
const PWST={n:0,quiet:0,drop:0};
{const _st=stop;stop=function(){if(!(play.on&&PWZ.on&&PWZ.c===ctx&&UI.pwStop!==false&&pwOn()&&!REC.on))return _st.apply(this,arguments);
  const w=pwWake;let other=false;pwWake=function(why){if(why==='stop')return;other=true;return w.apply(this,arguments)};
  try{return _st.apply(this,arguments)}finally{pwWake=w;PWST.n++;if(PWZ.on&&!other){PWST.quiet++;PWI.act=Math.min(PWI.act,performance.now()-PWI.hold-1)}}}}
{const _t=pwcTick;pwcTick=function(){if(!PWZ.on&&PWZ.c&&PWZ.c!==ctx){PWZ.c=null;PWST.drop++}return _t.apply(this,arguments)};clearInterval(PWZ.tm);PWZ.tm=setInterval(()=>pwcTick(),250)}
{const _ps=pwStat;pwStat=function(){const r=_ps.apply(this,arguments);try{r.stopQuiet=PWST.quiet}catch(e){}return r};PW_HOOKS.stat=pwStat}
PW_HOOKS.stop=()=>({stops:PWST.n,quiet:PWST.quiet,drop:PWST.drop});
/* ---- end task PW 11 ---- */
