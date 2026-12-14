/* ===== task CUL 5 (Ilja, 14 Dec 2026, picks 2B and 3B) =====
   2B: with Live mode on (body.lvmL), the track header meters of tracks other than the selected one update at most 30 times a second
       (the selected track, the Mixer and the master stay at the full rate). culRate(h,id) is asked once a frame per row by trackMeters.
       UI.culLv=false = off.
   3B: rest = no frames at all. In front, after 10 s with nothing going on (stopped, no held note, no modulators, nothing to redraw,
       silent, no mouse/keys/MIDI, no controller connected, no performance test running), the frame gate (AO.gate) shuts: the page asks the
       browser for no frames, so CPU and GPU go quiet. Timers, audio and the Push keep running. Twice a second the waiting frame callbacks run
       once (AO.pump, no browser frame), so anything finishing in the background (a measurement, a notification) still shows within 0.5 s.
       Any input, MIDI, redraw request, sound or Play opens the gate on the spot (the next screen refresh draws).
       OFF since v1.413 (Ilja, 14 Dec 05:14: keep drawing like other DAWs, no risk for live music): only UI.culIdle=true turns it on. */
CUL.lv=false;
function culRate(h,id){if(!CUL.lv||id===selT)return true;const n=performance.now();if(n-(h._culT||0)<31)return false;h._culT=n;return true}
const CULI={on:false,iv:0,wT:0,n:0,k:0,ms:10000};
function culIdleOK(now){try{if(UI.culIdle!==true||UI.culX===false||document.hidden||AO.gate||AO.lv||AOS.lv)return false;
  if(dirty||play.on||LIVE.size||EXFZ||PXF.mods||SZraf||md||ad||GVX.run)return false;
  if(MPQ.run||MPQ.todo>0||(WARPQ.jobs&&WARPQ.jobs.size)||MAP.et||MAP.tm)return false;/* background measuring or rendering still going: it is driven by frames */const r=CULI.ms;
  if(now-LACT<r||now-LINT<r||now-PXF.wake<r||now-PXF.loud<r||now-CULI.wT<r||now-LWH<r)return false;
  for(const f of PX_HOOKS.busy){try{if(f(now))return false}catch(e){return false}}
  if(typeof ifgSurfDev==='function'&&ifgSurfDev())return false;if(typeof BMK!=='undefined'&&BMK&&BMK.run)return false;
  if(ctx&&ctx.state==='running'&&ctx.currentTime-LHIT<r/1000)return false;return true}catch(e){return false}}
function culRest(){CULI.on=true;CULI.n++;AO.gate=true;CULI.k=0;CULI.iv=AO.nsi(()=>{try{if(dirty||play.on||LIVE.size||document.hidden||AOS.lv||AO.lv){culWake();return}if(++CULI.k%5===0&&AO.q.size)AO.pump()}catch(e){culWake()}},100)}
function culWake(){if(!CULI.on)return;CULI.on=false;CULI.wT=performance.now();if(CULI.iv){AO.nci(CULI.iv);CULI.iv=0}if(!AO.lv&&!AOS.lv){AO.open();try{dirty=true}catch(e){}}}
{const _f0=frame0;frame0=function(now){const r=_f0.apply(this,arguments);try{if(!CULI.on&&culIdleOK(performance.now()))culRest()}catch(e){}return r}}
for(const ev of['pointermove','pointerdown','wheel','keydown','touchstart','focus','resize','dragover','drop'])addEventListener(ev,culWake,{passive:true,capture:true});
document.addEventListener('visibilitychange',culWake);
{const _cm=ctlMsg;ctlMsg=function(){culWake();return _cm.apply(this,arguments)}}
try{const _run=AudioLab.run;AudioLab.run=function(){culWake();return _run.apply(this,arguments)}}catch(e){}
window.CUL_HOOKS={idle:()=>({on:CULI.on,n:CULI.n}),wake:culWake};
/* ===== end of task CUL 5 ===== */
