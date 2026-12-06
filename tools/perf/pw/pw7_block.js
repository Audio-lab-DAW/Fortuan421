/* ---- v0.7xx (task PW 7): a track waking in the web engine no longer wakes the whole web engine. While 421Thalamus played, the sleeping
   tracks' tick (slpTick, every 200 ms) woke a track of the needed path (a group or return the selected track plays into, once a member
   sounded) and resynced its effects' LFOs (a new oscillator, x.sync): PW 2c took that oscillator for a sound the page plays by itself,
   woke the AudioContext and kept it running 30 s (an oscillator has no length), again and again: in Fractals about 10 s into playback,
   6 live worklet processors, the context running (headless, stand-in engine). Now slpTick counts as the graph's own work, like tick,
   start and syncGraph (PWZ.ins). And a source the graph starts while the web engine rests is timed on the audio clock (pwcMapT, as PW 2c
   already did for parameters), so an LFO resynced during a rest keeps its phase after a wake. 421Thalamus off: nothing changes. ---- */
const PWY={mapped:0};
{const _sl=slpTick;slpTick=function(){PWZ.ins++;try{return _sl.apply(this,arguments)}finally{PWZ.ins--}}}
{for(const P of[AudioScheduledSourceNode.prototype,AudioBufferSourceNode.prototype]){if(!P.hasOwnProperty('start'))continue;const f=P.start;
  P.start=function(w){if(!PWZ.on||!PWZ.ins||this.context!==PWZ.c||!(w>0))return f.apply(this,arguments);const a=[...arguments];a[0]=pwcMapT(a[0],true);PWY.mapped++;return f.apply(this,a)}}}
PW_HOOKS.graphStarts=()=>PWY.mapped;
/* ---- end task PW 7 ---- */
