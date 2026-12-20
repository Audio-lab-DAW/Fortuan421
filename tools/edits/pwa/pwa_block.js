/* ---- task PWA (21 Dec 2026, bench B1 1.761: the page's own audio beside 421Thalamus). Two measured costs, one cause:
   1. Render ahead (task LT) switches itself on at every Play while the engine is at the Playing buffer (LT2.forced, also with the
      Settings switch off). While 421Thalamus plays, the web master is muted (nbMute), so its windows were rendered for nobody:
      Heavy song 141 offline renders = 4479 s of audio in 133 s (about 82 % of a core).
   2. Each window is then started as a buffer source on the live context by ltRaPump, outside the scheduler: PW 2c counts that as a
      sound the page plays ('sound'), wakes the rested web engine and keeps it awake for the window's length (up to 30 s). Windows
      follow each other faster than that, so the web graph never rested: every track's worklets ran all the time (about 77 process()
      calls a block, 40 % of a core) and syncGraph kept being called.
   Now: while 421Thalamus is the engine (pwOn()), ltRaPump renders nothing; tracks already handed over go back to live through LT's
   own path (ltLpOff: off until the next Play, as when the loop moves). When 421Thalamus gives up (T>W) the web engine plays live at
   once, and render ahead is back at the next Play. The loudness map (already never rendered while playing, task HVO) also waits 2 s
   after Stop, so Stop and a quick Stop-Play start no offline render. UI.pwaX=false: as before. pwaxStat() counts. ---- */
const PWAX={raSkip:0,raOff:0,mapWait:0,stopAt:-1e9,HOLD:2000};
function pwaxOn(){try{return UI.pwaX!==false}catch(e){return true}}
function pwaxNative(){try{return pwaxOn()&&pwOn()}catch(e){return false}}
{const _p=ltRaPump;ltRaPump=function(){if(!pwaxNative())return _p.apply(this,arguments);
  try{if(LTRA.on||LTRA.T.size){if(play.on&&ctx){PWAX.raOff++;ltLpOff();LT2.forced=false}}else if(play.on)PWAX.raSkip++}catch(e){}
  return Promise.resolve()}}
{const _s=stop;stop=function(){const was=play.on,r=_s.apply(this,arguments);if(was)PWAX.stopAt=performance.now();return r}}
{const _a=mapAnalyze;mapAnalyze=function(){const w=PWAX.HOLD-(performance.now()-PWAX.stopAt);
  if(w>0&&pwaxOn()&&!MPQ.run&&!play.on){PWAX.mapWait++;try{mapSchedule(w+50)}catch(e){}return Promise.resolve()}return _a.apply(this,arguments)}}
function pwaxStat(){return{on:pwaxOn(),native:pwaxNative(),raSkip:PWAX.raSkip,raOff:PWAX.raOff,mapWait:PWAX.mapWait,renderAhead:LTRA.on,windows:LTRA.st.win}}
window.PWA_HOOKS={stat:pwaxStat};
/* ---- end task PWA ---- */
