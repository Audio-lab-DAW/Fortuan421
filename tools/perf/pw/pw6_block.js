/* ---- v0.7xx (task PW 6): an armed instrument track no longer keeps the web engine awake. Until now any armed track kept the whole
   web engine running while 421Thalamus played (pwcWhy 'armed'), although the keys played on an instrument track go to the engine
   (task NB's live notes: voiceOn -> nbLiveOk -> live(), no web voice). Now 'armed' counts only a track that still needs the web engine:
   an audio track (input, monitoring, recording), t.rec, an instrument track the engine does not take live notes for (nbLiveOk false),
   and a track lane J's fast MIDI path plays straight into its worklet (LTF.tgt: the shell's MIDI reaches the web worklet there, not
   the engine; lane J hint in the log). Recording (REC.on, 'rec'), count-in, mic: as before. UI.pwArm===false: the old rule. ---- */
function pwaEng(t){try{if(UI.pwArm===false||!t||t.rec||t.kind!=='inst'||!nbLiveOk(t))return false;
  if(typeof LTF==='object'&&LTF&&LTF.tgt&&LTF.tgt.has(t.id))return false;return true}catch(e){return false}}
/* the armed tracks that keep the web engine awake (for the performance report and tests) */
PW_HOOKS.armed=()=>S.tracks.filter(t=>(t.arm||t.rec)&&!pwaEng(t)).map(t=>String(t.id));
/* ---- end task PW 6 ---- */
