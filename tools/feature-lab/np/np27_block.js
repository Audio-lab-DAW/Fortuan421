/* v0.000 (task NP 27, lane V): a MIDI keyboard plays 421Thalamus's instrument, not the web engine's copy. Lane J's fast MIDI
   notes (LT-3a: the shell reads the keyboard and posts its notes straight into the track's web worklet) took the armed track's
   keys before the live-notes path to the engine (task NB) saw them, so with 421Thalamus on a MIDI keyboard was heard from the web
   engine's instrument and effects (out of step with the engine's mix, and the web engine kept awake for it, PW 6's hint for
   lane J). Now the fast path steps aside for every track 421Thalamus plays live notes for (nbLiveOk): its keys go to the engine
   like the QWERTY piano's, Push's and the on-screen keys', with the sustain pedal (ccLive). A 1 s check notices the engine coming
   up or going and lets lane J's fast path set itself up again (ltFastSoon). 421Thalamus off, or UI.npFast===false: lane J's fast
   path exactly as before. The web engine is unchanged. LT_HOOKS.fastNotes() names such tracks with why '421Thalamus'.
   Wraps ltFastKind and ltFastEval (lane J's), nothing else of theirs is changed. Names npLf..., NPLF. */
const NPLF={sig:'',taken:new Set(),evals:0};
function npLfOn(){return UI.npFast!==false&&typeof NBE==='object'&&!!NBE.on&&!!NBE.ready}
function npLfTakes(t){try{return!!(t&&t.inst&&npLfOn()&&nbLiveOk(t))}catch(e){return false}}
{const _k=ltFastKind;ltFastKind=function(x){if(x&&x.inst&&x.id!=null&&npLfTakes(x)){NPLF.taken.add(x.id);return null}return _k.apply(this,arguments)}}
{const _e=ltFastEval;ltFastEval=function(){NPLF.taken.clear();NPLF.evals++;const r=_e.apply(this,arguments);
  try{for(const id of NPLF.taken)if(LTF.why.get(id)==='page')LTF.why.set(id,'421Thalamus')}catch(e){}return r}}
function npLfSig(){let A=null;try{A=nbApi()}catch(e){}return npLfOn()&&A&&A.live?'on':''}
setInterval(()=>{try{if(!ltFastOK())return;const s=npLfSig();if(s!==NPLF.sig){NPLF.sig=s;ltFastSoon()}}catch(e){}},1000);
/* end of task NP 27 */
