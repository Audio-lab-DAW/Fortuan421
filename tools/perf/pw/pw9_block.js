/* ---- v0.7xx (task PW 9): the web engine rests while stopped too, when nothing uses it. While 421Thalamus was on and the song stopped,
   pwcWhy said 'stopped' and the web AudioContext ran on: Fractals, headless, stand-in engine: 5 live worklet processors (meters, the
   master chain, tails) rendering silence all the time the song stood. Now, stopped, it rests once the page has been idle a moment:
   5 s after the last click, key or Stop (PWI.hold), with no note held (keys, pads, the piano roll's preview), the instrument browser
   closed, no sound started by the page still sounding (a buffer or oscillator started while stopped is watched like PW 2c's), the
   web master's loudness below -70 LUFS, and none of PW 2c's reasons (recording, an armed track the web plays, MIDI clock, the mic).
   A click or key wakes it at once (before the click's own handler runs); a preview, an audition, voiceOn, Play and resume() wake it
   as before (PW 2c). 421Thalamus off or UI.pwIdle===false: as before. pwStat().idleRests counts the rests made while stopped. ---- */
const PWI={act:performance.now(),hold:5000,n:0,why:''};
function pwiAct(){PWI.act=performance.now();if(PWZ.on&&!play.on)pwWake('input')}
for(const e of['pointerdown','keydown'])window.addEventListener(e,pwiAct,{capture:true,passive:true});
function pwiWhy(){const now=performance.now();if(now-PWI.act<PWI.hold)return'stopped';if(now-PWZ.wakeAt<3000)return'woken';
  if(PWZ.src.size){for(const x of PWZ.src)if(x.until<now)PWZ.src.delete(x);if(PWZ.src.size)return'sound'}
  try{if((LIVE instanceof Map&&LIVE.size)||(PRV.hs&&PRV.hs.length)||IBV.held.size)return'keys'}catch(e){}
  try{const ib=document.getElementById('ib');if(ib&&!ib.hidden)return'browser'}catch(e){}
  try{if(LM.w&&LM.M>-70)return'sound'}catch(e){}
  try{if(REC.on||(typeof NBR==='object'&&NBR.on))return'rec'}catch(e){}
  for(const t of S.tracks)if((t.arm||t.rec)&&!pwaEng(t))return'armed';
  try{if(typeof ftF39OutOn==='function'&&ftF39OutOn())return'midiclock'}catch(e){}
  try{if(typeof VXLIVE!=='undefined'&&VXLIVE.size)return'mic';if(typeof RBUF==='object'&&RBUF.src&&UI.retroSrc==='in')return'mic'}catch(e){}
  if(PWZ.c&&PWZ.c!==ctx)return'ctx';
  return''}
{const _w=pwcWhy;pwcWhy=function(){const r=_w.apply(this,arguments);if(r!=='stopped'||UI.pwIdle===false)return r;return PWI.why=pwiWhy()}}
{const _r=pwcRest;pwcRest=function(){const was=PWZ.on;_r.apply(this,arguments);if(!was&&PWZ.on&&!play.on)PWI.n++}}
{const _s=stop;stop=function(){PWI.act=performance.now();return _s.apply(this,arguments)}}
/* a sound the page starts by itself while stopped (outside the scheduler and the graph): wakes a resting engine and keeps it awake while it sounds */
{for(const P of[AudioScheduledSourceNode.prototype,AudioBufferSourceNode.prototype]){if(!P.hasOwnProperty('start'))continue;const f=P.start;
  P.start=function(w){if(play.on||PWZ.ins||UI.pwIdle===false||!ctx||this.context!==ctx||!pwOn())return f.apply(this,arguments);const a=[...arguments];
    if(PWZ.on){a[0]=pwcMapT(a[0],true);pwWake('sound')}
    const b=this.buffer,r=this.playbackRate?Math.abs(this.playbackRate.value)||1:1,x={until:performance.now()+1000*(b&&!this.loop?Math.min(600,b.duration/r+.3):30)};
    PWZ.src.add(x);this.addEventListener('ended',()=>PWZ.src.delete(x),{once:true});return f.apply(this,a)}}}
{const _ps=pwStat;pwStat=function(){const r=_ps.apply(this,arguments);try{r.idleRests=PWI.n;r.idleWhy=PWI.why}catch(e){}return r}}
PW_HOOKS.idle=()=>({rests:PWI.n,why:PWI.why,hold:PWI.hold});
/* ---- end task PW 9 ---- */
