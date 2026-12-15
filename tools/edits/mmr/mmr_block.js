/* ===== task MMR (15 Dec 2026, Mac mini B1 1.533 run): 421Thalamus Dual buffer never stays off when that is worse =====
   Seen: Heavy, 3 overloads in a whole 130 s run (Dual buffer on, 256) counted as "the live path ran out", so after the next Stop
   Auto turned Dual buffer off and the device went back to 512 with the whole song on its thread: 12 ms of work per 11.6 ms block,
   ~43 overloads a second for every later run (9.7k -> 44k), and the clean minute that turns it back on never came because the
   same overload counter kept resetting it. Now: (1) a handful of overloads (fewer than UI.mmrMin, 4) in one play is not a reason
   to turn Dual buffer off; (2) while Dual buffer is off for now, the overload rate is measured; when it is worse than with Dual
   buffer on (over 1 a second, or 3x the rate before), Dual buffer comes back at the next Stop and Auto does not turn it off again
   in this session; (3) see below. Switches: UI.mmrX=false = all off, UI.mmrGate=false = (1) off, UI.mmrBack=false = (2) off, UI.mmrCap=false = (3) off. MMR_HOOKS.n(). */
const MMR={on:{s:0,o:0},off:{s:0,o:0},last:-1,bad:false,pin:false,n:{gated:0,backs:0,pinned:0}};
function mmrOn(k){return UI.mmrX!==false&&UI['mmr'+k]!==false}
function mmrRate(x){return x.s>0?x.o/x.s:0}
function mmrTick(){if(UI.mmrX===false)return;const st=NBE.st,s=st&&st.twoBuf;if(!(NBE.on&&NBE.ready&&s&&play.on)){MMR.last=-1;return}
  const n=+s.liveRuns||0;if(MMR.last<0||n<MMR.last){MMR.last=n;return}const d=n-MMR.last;MMR.last=n;
  const b=(LT2.heavyA&&NBT.on===false)?MMR.off:(s.on?MMR.on:null);if(!b)return;b.s++;b.o+=d;
  if(b===MMR.off&&b.s>=5){const r=mmrRate(MMR.off),r0=mmrRate(MMR.on);if(r>Math.max(1,3*r0))MMR.bad=true}}
try{const _t=nbTwoTick;nbTwoTick=function(){const r=_t.apply(this,arguments);try{mmrTick()}catch(e){}return r}}catch(e){}   /* rides nbTwoTick's 1 s timer */
try{const _s=ltTwoStep;ltTwoStep=function(){
  if(!(NBE.on&&NBE.ready)||UI.mmrX===false||play.on||!ltPbAuto())return _s.apply(this,arguments);
  if(mmrOn('Back')&&LT2.heavyA&&MMR.bad){MMR.bad=false;MMR.pin=true;MMR.n.backs++;LT2.heavyA=false;LT2.up=false;LT2.down=false;LT2.clean=0;MMR.off={s:0,o:0};
    try{toast('Dual buffer is on again: the whole song on one path overloaded more than with Dual buffer. Auto keeps it on for this session.')}catch(e){}try{ltTwoPaint()}catch(e){}return}
  if(LT2.up&&LT2.pbA>=256&&!LT2.heavyA){
    if(MMR.pin&&mmrOn('Back')){LT2.up=false;MMR.n.pinned++;return}
    if(mmrOn('Gate')&&(+LT2.runsLast||0)<(+UI.mmrMin||4)){LT2.up=false;MMR.n.gated++;return}}
  const was=LT2.heavyA,r=_s.apply(this,arguments);if(!was&&LT2.heavyA)MMR.off={s:0,o:0};return r}}catch(e){}
/* (3) The automatic frame cap climbs back when the frames are cheap. Seen: Lightest ended at 30-48 fps (light Warp/Add/Push steps 29-30 fps)
   while a drawn frame cost about 8 ms on the main thread and the GPU process 19 %: after a busy step lowered the cap, a step up needed
   a few seconds with under 6 % late frames, which the occasional hitch never allowed. Now, when the median script time of a drawn frame is
   under 30 % of the faster step (scripts are about half of a frame's main-thread work), up to 15 % late frames still count as calm.
   The existing back-off (a step up that fails at once waits longer) stays. UI.mmrCap=false = off. */
const MMRC={d:new Float32Array(64),i:0,k:0,ups:0};
function mmrCheap(D,vs){if(!mmrOn('Cap')||D.n<=1||MMRC.k<16)return false;const a=Array.from(MMRC.d.subarray(0,Math.min(64,MMRC.k))).sort((x,y)=>x-y),m=a[a.length>>1];
  const ok=m<.3*vs*(D.n-1);if(ok)MMRC.ups++;return ok}
{const _f=frame0;frame0=function(now){const f0=FRN,t0=performance.now(),r=_f.apply(this,arguments);if(FRN!==f0&&UI.mmrX!==false){MMRC.d[MMRC.i]=performance.now()-t0;MMRC.i=(MMRC.i+1)&63;MMRC.k++}return r};try{Object.defineProperty(frame0,'name',{value:'frame0'})}catch(e){}}
window.MMR_HOOKS={n:()=>Object.assign({pin:MMR.pin,bad:MMR.bad,onRate:+mmrRate(MMR.on).toFixed(3),offRate:+mmrRate(MMR.off).toFixed(3)},MMR.n,{capCalm:MMRC.ups}),state:MMR};
/* ===== end of task MMR ===== */
