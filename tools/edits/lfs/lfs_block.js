/* ===== task LFS (Ilja, 17 Dec 01:15: "make sure the LFO is actually smooth ... it's good it literally shows what's going
   on, but the LFO needs to wave correctly"): the page works out LFO / Random / Steps once per frame. When a frame is late
   (opening a track, switching tracks: the device panel is rebuilt), the old code took one sample after the gap, so the
   page's copy of the wave jumped (in the web preview that jump was heard; 421Thalamus works the wave out per 128 samples
   and was not affected) and the picture drew a sharp corner. Free-running ones also lost time: each frame counted at
   most 0.1 s. Now the modulator is worked out on a fixed 60-per-second time grid: after a late frame the missing grid
   points are worked out at their own times (beat and clock of that moment, the full elapsed time for Free), so the
   phase never slips, the value continues where the wave really is, and the picture is the real wave on a real time
   axis. No new loop or timer: runs inside modTick, costs one modVal call per missed 16.7 ms (capped at 2 s).
   The past beat reaches task MLF's modVal through the hook MOD.bAt (null = the playhead now). Off: UI.lfsOff=true. */
const LFS={G:1000/60,n:{fill:0,drop:0}};
{const _mv=modVal;modVal=function(t,m,now,dt){if((m.type!=='lfo'&&m.type!=='rnd'&&m.type!=='steps')||UI.lfsOff===true)return _mv.apply(this,arguments);
  const st=MOD.st.get(m.id),G=LFS.G;if(!st||st.lfsT==null){const v=_mv.call(this,t,m,now,dt);const s2=MOD.st.get(m.id);if(s2)s2.lfsT=now;return v}
  let last=st.lfsT;const gap=now-last;
  if(gap>1.5*G){/* a late frame: the grid points it skipped, each at its own time */
    const bNow=curDisp(),bps=(S.bpm||120)/60,on=!!(play&&play.on);let tg=Math.max(last+G,now-119*G);const first=tg;
    try{for(;tg<now-G*.5;tg+=G){const at=tg,dtg=(at===first?at-last:G)/1000;if(on)MOD.bAt=bNow-(now-at)/1000*bps;_mv.call(this,t,m,at,dtg);LFS.n.fill++;last=at}}
    finally{MOD.bAt=null}}
  const v=_mv.call(this,t,m,now,(now-last)/1000);
  /* the picture keeps one point per grid step: a frame sooner than the grid replaces the newest point */
  if(now-last<G*.5){const H=MOD.hist.get(m.id);if(H&&H.length>1){H.splice(H.length-2,1);LFS.n.drop++}}else st.lfsT=last+G*Math.max(1,Math.round((now-last)/G));
  if(st.lfsT>now+G)st.lfsT=now;return v}}
/* ===== end task LFS ===== */
