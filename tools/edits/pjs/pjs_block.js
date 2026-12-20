/* ===== task PJS (Ilja, 20 Dec 2026: "the playhead and the wave scroll on the bottom, they jitter back and forth when you play"):
   the display clock (CLK, DISP_T) that the arrangement playhead, the follow scroll and the Map wave all read never steps back while
   playing. Before, a reading more than 80 ms off snapped the clock to it (back or forth: back and forth again on a noisy or stalled
   audio clock, e.g. a waking web engine whose clock has not resumed yet), and on a 240 Hz screen the 6 % easing per frame was four
   times as strong as at 60 Hz. Now: easing by time (0.25 s), at most half a frame's time of correction per frame (the playhead runs
   between 0.5x and 1.5x speed, never backwards), a clock reading that stood still for over 60 ms is ignored (the prediction goes on),
   a jump only when the reading is more than 0.5 s off (seek, long stall). UI.pjsOff=true = as before. pjsStat() = the counters. ===== */
const PJS={snap:0,slew:0,frz:0,held:0,n:0,raw:NaN,rawP:0};
{const _pjsCt=clockTick;clockTick=function(fnow){if(UI.pjsOff)return _pjsCt.apply(this,arguments);
  if(!ctx||!play.on){CLK.t=null;DISP_T=null;PJS.raw=NaN;return}
  const pn=performance.now();let now=fnow||pn,raw=ctx.currentTime,m=raw+(now-pn)/1000;
  try{if(ctx.getOutputTimestamp){const ts=ctx.getOutputTimestamp();if(ts&&ts.contextTime>0&&ts.performanceTime>0){raw=ts.contextTime;m=ts.contextTime+(now-ts.performanceTime)/1000}}}catch(e){}
  PJS.n++;
  if(CLK.t==null||!isFinite(CLK.t)){CLK.t=m;CLK.p=now;PJS.raw=raw;PJS.rawP=now;DISP_T=CLK.t;return}
  if(now<CLK.p)now=CLK.p;/* a frame time older than the last one (two callers in one frame): no time passed */
  const dt=(now-CLK.p)/1000,pred=CLK.t+dt,err=m-pred;
  /* the audio clock did not move although the screen did: a waking or late engine; its reading is stale, keep predicting */
  let still=false;if(raw!==PJS.raw){PJS.raw=raw;PJS.rawP=now}else if(now-PJS.rawP>60)still=true;
  let t;
  if(Math.abs(err)>.5){t=m;PJS.snap++}
  else if(still){t=pred;PJS.frz++}
  else{let c=err*(1-Math.exp(-dt/.25));const lim=dt*.5;if(c>lim){c=lim;PJS.slew++}else if(c<-lim){c=-lim;PJS.slew++}t=pred+c}
  if(t<CLK.t&&Math.abs(err)<=.5){t=CLK.t;PJS.held++}
  CLK.t=t;CLK.p=now;DISP_T=t}}
function pjsStat(){return{on:!UI.pjsOff,frames:PJS.n,snap:PJS.snap,slew:PJS.slew,stale:PJS.frz,held:PJS.held}}
/* ===== end task PJS ===== */
