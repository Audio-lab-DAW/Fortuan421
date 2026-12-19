/* ===== task VSB (Ilja, 17 Dec 2026: "when you're in the browser and you pick a VST and you test it out, and then you double click to
   choose a VST, it resets the VST ... sometimes no sound comes out", "the window button is not showing up on the device"):
   a VST3 picked in the browser while CHANGING a track's instrument or effect (task D's live swap, chgSwap) stayed in its browser form
   (no instance key) until Keep: 421Thalamus never got it, so it was silent, said 'Not processing yet', and had no window button;
   Keep then made a brand new instance (the 'reset'). Now the swap turns it into the project's VST3 form at once (nbVbFix, a key of
   its own) and sends the song, so it plays while you try it, its window can open, and Keep keeps that very instance.
   Also: a plug-in window comes back without waiting for a frame when the page is shown again (the black hole after another desktop).
   Off switch: UI.vsbOff=true. ===== */
function vsbOn(){return UI.vsbOff!==true}
function vsbSend(){try{if(NBE.on&&NBE.ready)nbRun(()=>nbSend(false))}catch(e){}}
{const _s=chgSwap;chgSwap=function(k){const C=CHG,r=_s.apply(this,arguments);
  if(!vsbOn()||!C||CHG!==C)return r;
  try{const P=C.mode==='fx'?FXDEF[k]:PRESETS[k];if(P&&P.nbv&&NBVB.pl.size&&nbVbFix()){if(C.mode==='inst'&&ib&&ib.t)ib.t.inst=C.t.inst;
      if(typeof ibxOpen==='function'&&ibxOpen())ibxStrip();else renderFx();vsbSend()}}catch(e){console.warn('task VSB swap',e)}
  return r}}
{const _e=chgEnd;chgEnd=function(keep){const C=CHG,was=C&&C.t&&C.mode==='inst'?C.t.name:null,r=_e.apply(this,arguments);
  if(!vsbOn()||!C)return r;
  try{const t=C.t,P=PRESETS[C.cur];
    /* a VST3 kept on a track named after its old instrument: the plug-in's name (not 'VST3 plug-in') */
    if(keep&&C.mode==='inst'&&t&&t.inst&&t.inst.preset==='vst3'&&P&&P.nbv&&PRESETS.vst3&&t.name===PRESETS.vst3.name&&was!==t.name){t.name=P.name;try{renderHeaders()}catch(e){}}
    vsbSend()}catch(e){console.warn('task VSB end',e)}
  return r}}
/* the page shown again (back from another desktop, unminimised): the plug-in frames go at once, not on the next animation frame */
document.addEventListener('visibilitychange',()=>{if(!vsbOn()||document.hidden||typeof NBF!=='object'||!NBF.m.size)return;const A=nbApi();if(!A)return;
  for(const f of NBF.m.values()){if(f.q){cancelAnimationFrame(f.q);f.q=0}A.cmd('editor',Object.assign({key:f.key,action:'frame',page:true},nbPfHole(f))).catch(()=>{})}});
/* ===== end task VSB ===== */
