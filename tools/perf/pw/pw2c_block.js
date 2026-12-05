/* ---- v0.7xx (task PW 2c): the web engine's audio clock stops while 421Brain plays. PW 1 and 2 stopped its notes and put its tracks
   to sleep; the AudioContext still ran (the master chain's clipper, the meters' worklet, the selected track's path: 5 live processors,
   about 12 % load headless). Now, about a second into a playback that 421Brain plays, the page suspends the AudioContext and keeps the
   transport on a clock of its own (performance.now(), continuous with the audio clock at that moment; the display's output latency is
   kept), so the playhead, the scheduler, follow, MIDI clock and every reader of ctx.currentTime carry on as before. Nothing is
   scheduled into the web engine while it rests. It wakes (the audio clock runs again and the transport is moved by the time it rested,
   so nothing jumps) on Stop, on 421Brain off, on a sound the page plays itself (a preview, an audition, a key or pad played in the web
   engine, a buffer or oscillator started outside the scheduler, Play and the graph, kept awake while it sounds, at most 30 s) and when one of these holds (then it
   does not rest at all): the click or the count-in, recording or an armed track, MIDI clock or time code out, the Sing Synth's live
   input or the input as the retro source, the master selected, or the devices panel showing a display that still reads the web engine
   (Compressor, Limiter, OTT, multiband, Ducker, Gate, EQ of the selected track's path: until PW 3 brings those from 421Brain). Rests
   again 3 s after the last wake. Parameter moves made while it rests are timed on the audio clock (mapped back), so they land
   in order after a wake. UI.pwSusp===false, or 421Brain off: as before (the web engine bit for bit). pwStat() reports it. ---- */
const PWZ={on:false,c:null,v0:0,p0:0,lat:0,shift:0,wakeAt:-1e9,off:new Map(),ins:0,src:new Set(),n:0,wakes:{},since:0,ms:0,visAt:-1e9,vis:false,why:'',tm:0};
const PWZ_DISP=/^(comp|limit|ott|mband|duck|gate|eq)$/;
function pwcCT(){return Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'currentTime').get.call(PWZ.c||ctx)}
function pwcV(){return PWZ.v0+(performance.now()-PWZ.p0)/1000}
/* a time on the transport's clock while resting -> the same moment on the audio clock (which stood still since the rest began) */
function pwcMapT(t,own){if(!PWZ.on||!(t>0))return t;if(!own&&PWZ.off.size){/* an offline render is being set up: its times (0 to its length) stay */
    const now=performance.now();let m=0;for(const[k,x]of PWZ.off){if(x.until<now)PWZ.off.delete(k);else m=Math.max(m,x.dur)}if(t<=m+.01)return t}
  return Math.max(0,t-(pwcV()-pwcCT()))}
/* why the web engine must keep running now ('' = it may rest) */
function pwcWhy(){if(UI.pwSusp===false)return'off';if(!ctx)return'ctx';if(!pwOn())return'brain';if(!play.on)return'stopped';
  if(play.counting||ctx.currentTime<play.t0+.6)return'count';if(S.click&&UI.clickPlay!==false)return'click';
  const now=performance.now();if(now-PWZ.wakeAt<3000)return'woken';if(PWZ.src.size){for(const x of PWZ.src)if(x.until<now)PWZ.src.delete(x);if(PWZ.src.size)return'sound'}
  try{if(REC.on||(typeof NBR==='object'&&NBR.on))return'rec'}catch(e){}
  for(const t of S.tracks)if(t.arm||t.rec)return'armed';
  try{if(typeof ftF39OutOn==='function'&&ftF39OutOn())return'midiclock'}catch(e){}
  try{if(typeof VXLIVE!=='undefined'&&VXLIVE.size)return'mic';if(typeof RBUF==='object'&&RBUF.src&&UI.retroSrc==='in')return'mic'}catch(e){}
  if(PWZ.c&&PWZ.c!==ctx)return'ctx';
  const need=pwNeed();if(!need)return'master';
  if(now-PWZ.visAt>500){PWZ.visAt=now;const el=document.getElementById('fx');PWZ.vis=!!(el&&!el.hidden&&el.getClientRects().length)}
  if(PWZ.vis)for(const id of need){const t=S.tracks.find(x=>String(x.id)===id);if(t&&(t.fx||[]).some(f=>f&&f.on!==false&&PWZ_DISP.test(f.type)))return'display'}
  return''}
function pwcRest(){if(PWZ.on||!ctx||ctx.state!=='running')return;const c=ctx,p=performance.now(),v=c.currentTime;let lat=0;
  try{const ts=c.getOutputTimestamp&&c.getOutputTimestamp();if(ts&&ts.contextTime>0&&ts.performanceTime>0)lat=v-(ts.contextTime+(p-ts.performanceTime)/1000)}catch(e){}
  PWZ.c=c;PWZ.v0=v;PWZ.p0=p;PWZ.lat=Math.min(.5,Math.max(0,lat));
  Object.defineProperty(c,'currentTime',{configurable:true,get:pwcV});
  Object.defineProperty(c,'state',{configurable:true,get:()=>'running'});/* the watchdog, keep-awake and the click-to-resume handlers see a running engine */
  c.getOutputTimestamp=function(){return{contextTime:pwcV()-PWZ.lat,performanceTime:performance.now()}};
  c.resume=function(){pwWake('resume');return c.resume()};
  PWZ.on=true;PWZ.n++;PWZ.since=p;AudioContext.prototype.suspend.call(c).catch(()=>{})}
function pwWake(why){if(!PWZ.on)return;const c=PWZ.c,V=pwcV();for(const k of['currentTime','state','getOutputTimestamp','resume'])try{delete c[k]}catch(e){}
  PWZ.on=false;PWZ.ms+=performance.now()-PWZ.since;PWZ.wakeAt=performance.now();PWZ.wakes[why]=(PWZ.wakes[why]||0)+1;PWZ.why=why;
  if(c===ctx){const D=V-c.currentTime;PWZ.shift+=D;if(play.on)play.t0-=D;if(CLK.t!=null)CLK.t-=D;if(DISP_T!=null)DISP_T-=D;try{CPU.ref=null}catch(e){}try{KLAST-=D}catch(e){}}
  AudioContext.prototype.resume.call(c).catch(()=>{})}
function pwcTick(){const why=pwcWhy();if(PWZ.on){if(why&&why!=='woken')pwWake(why)}else if(!why)pwcRest()}
/* parameter moves and starts while resting land on the audio clock; a sound started outside the scheduler wakes the engine */
{const AP=AudioParam.prototype;for(const[m,i]of[['setValueAtTime',1],['linearRampToValueAtTime',1],['exponentialRampToValueAtTime',1],['setTargetAtTime',1],['setValueCurveAtTime',1],['cancelScheduledValues',0],['cancelAndHoldAtTime',0]]){const f=AP[m];if(typeof f!=='function')continue;
    AP[m]=function(){if(!PWZ.on)return f.apply(this,arguments);const a=[...arguments];a[i]=pwcMapT(a[i]);return f.apply(this,a)}}
  for(const P of[AudioScheduledSourceNode.prototype,AudioBufferSourceNode.prototype]){if(!P.hasOwnProperty('start'))continue;const f=P.start;
    P.start=function(w){if(!PWZ.c||this.context!==PWZ.c)return f.apply(this,arguments);const a=[...arguments];
      if(!PWZ.ins&&play.on){if(PWZ.on){a[0]=pwcMapT(a[0],true);pwWake('sound')}const b=this.buffer,r=this.playbackRate?Math.abs(this.playbackRate.value)||1:1,
        x={until:performance.now()+1000*(b&&!this.loop?Math.min(30,b.duration/r+.3):30)};PWZ.src.add(x);this.addEventListener('ended',()=>PWZ.src.delete(x),{once:true})}
      return f.apply(this,a)}}}
/* offline renders (the overview's analysis, freezes, bounces) never need the live engine; their own times are told apart by their length */
{const OA=window.OfflineAudioContext;if(OA){const X=class extends OA{constructor(...a){super(...a);try{PWZ.off.set(this,{dur:this.length/this.sampleRate,until:performance.now()+120000})}catch(e){}}
    startRendering(){const p=super.startRendering(),d=()=>PWZ.off.delete(this);p.then(d,d);return p}};window.OfflineAudioContext=X}}
/* the scheduler's, Play's and the graph's own sources are not sounds the page plays by itself */
{const _t=tick;tick=function(){PWZ.ins++;try{return _t.apply(this,arguments)}finally{PWZ.ins--}}}
{const _s=start;start=function(){PWZ.ins++;try{return _s.apply(this,arguments)}finally{PWZ.ins--}}}
{const _g=syncGraph;syncGraph=function(){PWZ.ins++;try{return _g.apply(this,arguments)}finally{PWZ.ins--}}}
{const _s=stop;stop=function(){pwWake('stop');PWZ.wakeAt=-1e9;return _s.apply(this,arguments)}}
{const _m=nbMute;nbMute=function(){pwWake('mute');return _m.apply(this,arguments)}}
{const _v=voiceOn;voiceOn=function(){pwWake('keys');return _v.apply(this,arguments)}}
{const _p=preview;preview=function(){pwWake('preview');return _p.apply(this,arguments)}}
{const _n=pwNeed;pwNeed=function(){const r=_n.apply(this,arguments);if(r===null&&PWZ.on)pwWake('all');return r}}
{const _w=pwWeb;pwWeb=function(t,need){if(PWZ.on&&need){PWR.skip++;return false}return _w.apply(this,arguments)}}
PWZ.tm=setInterval(pwcTick,250);
{const _ps=pwStat;pwStat=function(){const r=_ps.apply(this,arguments);try{r.resting=PWZ.on;r.rests=PWZ.n;r.restMs=Math.round(PWZ.ms+(PWZ.on?performance.now()-PWZ.since:0));r.wakes=Object.assign({},PWZ.wakes);r.keepsRunning=PWZ.on?'':pwcWhy();if(PWZ.c)r.ctx=Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(PWZ.c)}catch(e){}return r};PW_HOOKS.stat=pwStat}
PW_HOOKS.resting=()=>PWZ.on;PW_HOOKS.wake=pwWake;
/* ---- end task PW 2c ---- */
