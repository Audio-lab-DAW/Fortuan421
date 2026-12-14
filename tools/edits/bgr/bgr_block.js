/* ===== task BGR (Ilja, 13 Dec 2026, 23:19 Brussels; fixes #14-#16 of the benchmark B1 v1.371 performance pass): the background rules.
   "Fortuan must NEVER stutter. Sound never stutters. Push and controllers stay live at once in every state, no sleep ever. In the background
   it may drop to 30 fps, but levels and the playhead must still look smooth."
   - Behind another window (away, but the window is still shown): the screen keeps drawing at 30 frames a second in even steps (every 2nd
     refresh at 60 Hz, every 4th at 120, every 8th at 240) through the automatic frame cap's gate, so every loop follows. Timers, audio and
     controllers run as in front; nothing freezes. Before, the page stopped drawing 0.15 s after losing the focus (0-4 fps in all 29 runs).
   - Minimised or hidden: no page frames at all (the old level 1/2 rules), but never level 2 (timers taken away, audio suspended) while
     something plays or records, and never while a controller is connected (no 5-minute limit any more: IFG 3's ifgSurfDev timeout is off).
   - The desktop app is told 'keep awake' (no App Nap) whenever the page is away and not frozen, so the system cannot stop its timers either.
   Off switch: UI.bgr=false = the old rules (UI.bgrCtl=false brings back the controller's 5-minute limit). Names start with bgr / BGR. ===== */
const BGR={on:false,base:0,t:-1,v:true,n:{behind:0,guard:0},since:0};
function bgrOn(){return typeof UI==='undefined'||UI.bgr!==false}
/* the window is away but can still be seen: shown, not minimised, the page visible */
function bgrVisible(){if(document.visibilityState!=='visible'||AOS.gone)return false;const h=AOS.host;if(h&&(h.visible===false||h.minimized===true))return false;return true}
/* behind: away (not in front) and still visible */
function bgrBehind(){return bgrOn()&&aoOn()&&!AOS.fg&&bgrVisible()}
{const _l=aoLevel;aoLevel=function(lv){
  if(lv===2&&bgrOn()&&(aoPlaying()||bgrCtlDev())){lv=1;BGR.n.guard++}/* #16: never take the timers away while playing, recording or with a controller */
  if(lv>=1&&bgrBehind()){const was=AOS.lv;AOS.lv=1;if(!BGR.on){BGR.on=true;BGR.base=0;BGR.n.behind++;BGR.since=performance.now()}
    if(was===2){aoResume();AOS.n.wake++}
    if(AO.gate||AO.lv){AO.lv=0;AO.ivOn();AO.flush();AO.open();try{dirty=true}catch(e){}}
    document.documentElement.classList.add('aobg');/* decorative CSS animations stay paused behind; canvases, meters and the playhead run */
    return}
  if(BGR.on){BGR.on=false;if(lv>=1)AOS.lv=0}/* leaving 'behind' for minimised: the old rule applies again from scratch */
  return _l.call(this,lv)}}
{const _f=aoFront;aoFront=function(){BGR.on=false;return _f.apply(this,arguments)}}
/* behind, the frame loop does the sound's automation and modulators itself: no second 30 Hz timer, no frame pump */
{const _s=aoSound;aoSound=function(on){return _s.call(this,!!on&&!BGR.on)}}
{const _p=aoPump;aoPump=function(on){return _p.call(this,!!on&&!BGR.on)}}
/* controllers: connected = live, no time limit (Ilja: "no sleep ever") */
function bgrCtlDev(){try{if(typeof CTL!=='object'||!CTL||!CTL.devs)return null;for(const d of CTL.devs.values())if(d&&d.prof&&!(typeof ctlOff==='function'&&ctlOff(d)))return d}catch(e){}return null}
{const _d=ifgSurfDev;ifgSurfDev=function(){if(!bgrOn()||UI.bgrCtl===false)return _d.apply(this,arguments);return bgrCtlDev()}}
/* no App Nap while the page is away and not frozen (sound, work, controller, or behind) */
aoHost=function(){const HA=AOS.ha;if(!HA||!HA.set)return;const keep=aoPlaying()||(AOS.lv===1&&bgrOn())||(AOS.lv>0&&!!ifgSurfDev()),s={playing:keep,frozen:AOS.lv===2,level:AOS.lv},k=s.playing+'|'+s.level;if(k!==AOS.hk){AOS.hk=k;try{HA.set(s)}catch(e){}}};
/* 30 frames a second in even steps while behind, through the automatic cap's gate (task PR3 / PCU 18), so all loops follow */
{const _o=pr3DynOn;pr3DynOn=function(){return _o.apply(this,arguments)||BGR.on}}
{const _g=pr3DynGate;pr3DynGate=function(now){if(!BGR.on)return _g.apply(this,arguments);if(BGR.t===now)return BGR.v;BGR.t=now;
  let hz=60;try{hz=FPS.real||FPS.hz||60}catch(e){}const vs=1000/hz,k=Math.max(1,Math.round(hz/30));if(!BGR.base){BGR.base=now;return BGR.v=true}
  return BGR.v=Math.round((now-BGR.base)/vs)%k===0}}
window.BGR_HOOKS={frames:()=>AO.pcu.fr||0,play:(on,loop)=>{try{if(loop){S.loop=true;S.loopRange={a:0,b:16}}if(on){ensureCtx();if(!play.on)start()}else if(play.on)stop()}catch(e){console.warn('task BGR',e)}return!!play.on},st:BGR,behind:bgrBehind,visible:bgrVisible,ctl:bgrCtlDev,info:()=>({playing:aoPlaying(),lv:AOS.lv,why:AOS.why,fg:AOS.fg,behind:BGR.on,gate:AO.gate,aolv:AO.lv,vis:document.visibilityState,focus:document.hasFocus(),host:AOS.host?{...AOS.host}:null})};
/* ===== end task BGR ===== */
