/* task WFX stage 21 (Ilja 16 Dec 2026, 01:15): "When you change the quantize on the warp and it's playing, it should change it live ... or if you're dragging
   around any markers. Because right now it has to go back and play the clip again before you hear the difference." and "There are two sliders behind each
   other ... Should be one or the other."
   1. Live swap: a warped clip that is playing keeps a handle on its buffer player (I.wsrc, set in schedule); when a new render of it (or of a repeat or
      linked copy sharing it) arrives, a new player starts 40 ms ahead at the same place in the song and the two cross over in 25 ms. Playback never stops.
      (The web engine; clips that 421Thalamus plays get the new render the way they always did.)
   2. Only one panel hangs under the bar: opening Sensitivity closes Amount and the other way round. Off: UI.wfxX=false. */
function wfxSwap(c){try{if(UI.wfxX===false||UI.wfxSwap===false||!play.on||!ctx||!c||!c.warp||!c.warp.on)return 0;const I=INST.get(c.id+':'+play.pass);if(!I||!I.wsrc||!I.wsrc.g)return 0;
  const W=srcView(c);if(!W||!W.buf||W.buf===I.wsrc.src.buffer)return 0;const t0=ctx.currentTime+.04,b=beatOf(secOf(play.b0)+(t0-play.t0)),bFrom=b-c.start;if(bFrom<=0||bFrom>=c.len-.01)return 0;
  const[o1,d1]=clipAudioSpan(c,bFrom);if(!(d1>0))return 0;const s=ctx.createBufferSource(),g=ctx.createGain();s.buffer=W.buf;g.gain.setValueAtTime(0,t0);g.gain.linearRampToValueAtTime(1,t0+.025);s.connect(g);g.connect(I.in);s.start(t0,o1,d1);reg(ctx,s);
  const O=I.wsrc;try{O.g.gain.cancelScheduledValues(t0);O.g.gain.setValueAtTime(1,t0);O.g.gain.linearRampToValueAtTime(0,t0+.025);O.src.stop(t0+.03)}catch(e){}I.wsrc={src:s,g};WFX.swaps=(WFX.swaps||0)+1;return 1}catch(e){console.error('Fortuan warp live swap',e);return 0}}
{const _wd=warpDone;warpDone=function(e){const r=_wd.apply(this,arguments);try{const d=e&&e.data;if(d&&d.t!=='ons'&&d.cid!=null&&play.on){const c=typeof wzClipById==='function'?wzClipById(d.cid):null;if(c){const M=typeof wraMates==='function'?wraMates(c):[c];for(const q of M)wfxSwap(q)}}}catch(er){}return r}}
try{if(WARPQ.w)WARPQ.w.onmessage=warpDone}catch(e){}
{const _o=wzHpOpen;wzHpOpen=function(){try{if(typeof wfxQAClose==='function')wfxQAClose()}catch(e){}return _o.apply(this,arguments)}}
if(typeof wfxQAOpen==='function'){const _q=wfxQAOpen;wfxQAOpen=function(){try{if(wfxHpOn())wzHpClose()}catch(e){}return _q.apply(this,arguments)}}
/* Ilja 16 Dec 01:17: dragging a marker with Snap on "jitters around as if it doesn't know where to go ... Sometimes it doesn't snap on where the grid is".
   Measured: with Snap 1/4 the marker also jumped to hits of the other tracks within 8 px (6.02, 6.55, 6.95 ... between the grid lines, and back again).
   Now Snap is one thing: a grid snap lands only on its grid lines, "Only hits on other tracks" only on hits, Free is free (⌘/Alt still frees it). */
{const _s=wzSnapB;wzSnapB=function(c,b,e,og){if(UI.wfxX===false||!WZ.on||c!==WZ.c)return _s.apply(this,arguments);const m=UI.wzSnap||'song';if(e&&(e.metaKey||e.altKey)||m==='free')return b-og;if(m==='hits')return _s.apply(this,arguments);
  if(m==='song')return snapA(b,false)-og;const st=wzStep();return Math.round(b/st)*st-og}}
