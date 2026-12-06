/* v0.000 (task NP 24, lane V): MIDI clock and MIDI time code out no longer keep the web engine awake while 421Thalamus plays.
   Until now lane PW's rest (pwcWhy) kept the web engine running whenever the clock or time code was sent ('midiclock'), because
   the time stamps came from the web audio clock. Since NP 22 the time stamps follow what 421Thalamus says it plays ('where'), and
   while the web engine rests its clock is the transport's own (PWZ), so the clock and time code need nothing from it: once the
   shift to 421Thalamus is measured (NPMC.D, three answers or more), pwcWhy is asked as if no clock were sent (the other reasons
   stay). When the web engine wakes in the middle of a playback (a preview, a wake by hand), its clock jumps back by the time it
   rested (PWZ.shift); the clock's and time code's anchors move by the same amount, so the next tick follows the last one with no
   gap, no burst, no new song position or full frame (before, the tempo branch re-anchored and resent a full frame). 421Thalamus
   off, an engine without 'where', or UI.npMcRest===false: as before. Names npMr..., NPMR. */
const NPMR={shift:0,shifted:0,off:null,hold:0};
function npMrOk(){try{return UI.npMcRest!==false&&typeof PWZ==='object'&&!!FT39.o&&npMcOn()&&NPMC.D!=null&&NPMC.S.length>=3}catch(e){return false}}
{const _w=pwcWhy;pwcWhy=function(){if(!npMrOk())return _w.apply(this,arguments);const o=ftF39OutOn;ftF39OutOn=()=>false;try{return _w.apply(this,arguments)}finally{ftF39OutOn=o}}}
/* a wake seen (PWZ.shift moved): the anchors move with it and the time stamps' offset carries on; for 3 s the offset moves at most
   0.5 ms a stamp towards the woken clock's (whose first output time stamps after a resume can be stale, and whose latency can
   differ from the one measured at the rest), so FT-F39a's reset on a 15 ms jump never makes the clock stumble */
function npMrSync(){const d=PWZ.shift-NPMR.shift;if(!d)return;NPMR.shift=PWZ.shift;const o=FT39.o;if(!o)return;
  if(o.c&&o.c.A)o.c.A={t:o.c.A.t-d,s:o.c.A.s};if(o.m&&o.m.A)o.m.A={t:o.m.A.t-d,s:o.m.A.s};
  if(o.key){const k0=o.key[0]-d;o.key=[Math.abs(k0-play.t0)<1e-6?play.t0:k0,o.key[1],o.key[2]]}
  if(NPMR.off!=null){FT39.off=NPMR.off+d*1000;NPMR.hold=performance.now()+3000}NPMR.shifted++}
{const _r=ftF39Run;ftF39Run=function(){try{npMrSync()}catch(e){}try{return _r.apply(this,arguments)}finally{NPMR.off=FT39.off}}}
{const _p=NPMC.perf0;NPMC.perf0=function(t){try{npMrSync()}catch(e){}const o=FT39.off,r=_p.apply(this,arguments);
  if(o!=null&&FT39.off!=null&&Math.abs(FT39.off-o)>.5&&performance.now()<NPMR.hold){FT39.off=o+(FT39.off>o?.5:-.5);return t*1000+FT39.off+(+ftF39Cfg().ofs||0)}
  if(FT39.o)NPMR.off=FT39.off;return r}}
/* end of task NP 24 */
