/* v0.000 (task NP 18, lane V): the safety limiter's ceiling in 421Brain. In the web engine every sound passes the safety limiter
   (Settings > Audio, 'Safety limiter on the master' and 'Headphone safety ceiling', UI.limiter and UI.ceil: limSet's soft curve)
   before it reaches the output. With 421Brain playing, the mix never passes it: only the engine's hard stop at full scale was left.
   Now the ceiling goes to the engine with the listening settings ('listen' gains "ceil": dB, alengine 0.65, np_listen.h): a soft
   curve, the sound below 82 % of the ceiling untouched sample for sample, peaks bent smoothly up to the ceiling and never past it.
   The limiter switched off or bit-perfect output: no "ceil" (the engine's stage off). Live sound only; exports are never touched
   (as in the web engine). An older engine ignores the field. The web engine is unchanged. Names npCl..., NPCL. */
const NPCL={lo:-24,hi:0};
function npClWant(){if(typeof UI==='undefined'||!UI||UI.bitPerfect||UI.limiter===false)return null;const c=Number(UI.ceil??-1);return isFinite(c)?Math.max(NPCL.lo,Math.min(NPCL.hi,c)):-1}
{const _w=npLsWant;npLsWant=function(){const r=_w.apply(this,arguments);try{const c=npClWant();if(c!=null&&r)r.ceil=c}catch(e){console.warn('Fortuan 4:2:1 safety ceiling (421Thalamus)',e)}return r}}
/* end of task NP 18 */
