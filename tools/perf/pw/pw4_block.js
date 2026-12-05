/* ---- v0.7xx (task PW 4a): 421Brain's knob check runs on change only. Before: nbKnobs built the whole light scene (nbScene, nbSkel,
   nbVals) every 25 ms while 421Brain was on, playing or stopped, to find a knob that moved: about 20 ms of main thread a second
   (Fractals, headless) for nothing most of the time. Now it runs when something can have moved a value: changed() (edits, undo,
   automation moving a knob, presets, the Assistant), the mouse, wheel, keys, form inputs, a controller's MIDI, and for 400 ms after
   each of those (values that land a frame later). Every 200 ms it still checks anyway; if that finds a value that moved without any
   of these signals, it checks every 25 ms again for 2 s (a source the signals miss keeps its old rate after one late step).
   UI.pwKnobs===false or 421Brain off: as before. pwStat() gives runs and skips. ---- */
const PWKN={gen:0,seen:-1,hot:0,last:0,runs:0,skips:0,heal:0};
function pwKnobGate(){if(UI.pwKnobs===false)return true;let again=false;try{again=!!NBP.again}catch(e){}if(again)return true;const now=performance.now();
  if(PWKN.gen!==PWKN.seen){PWKN.seen=PWKN.gen;PWKN.hot=now+400;return true}if(now<PWKN.hot)return true;
  if(now-PWKN.last>=200){PWKN.last=now;return 2}return false}
{const _nk=nbKnobs;nbKnobs=function(){const g=pwKnobGate();if(!g){PWKN.skips++;return}PWKN.runs++;if(g===2)PWKN.last=performance.now();let was=false;try{was=!!NBP.busy}catch(e){}
  const r=_nk.apply(this,arguments);try{if(g===2&&!was&&NBP.busy){PWKN.heal++;PWKN.hot=performance.now()+2000}}catch(e){}return r}}
{const _c=changed;changed=function(){PWKN.gen++;return _c.apply(this,arguments)}}
{const _m=ctlMsg;ctlMsg=function(){PWKN.gen++;return _m.apply(this,arguments)}}
{const pk=e=>{if(e.type!=='pointermove'||e.buttons)PWKN.gen++};for(const ev of['pointerdown','pointermove','pointerup','wheel','keydown','keyup','input','change'])window.addEventListener(ev,pk,{capture:true,passive:true})}
{const _ps=pwStat;pwStat=function(){const r=_ps.apply(this,arguments);try{r.knobChecks=PWKN.runs;r.knobSkips=PWKN.skips;r.knobHeals=PWKN.heal}catch(e){}return r};PW_HOOKS.stat=pwStat}
/* ---- end task PW 4a ---- */
