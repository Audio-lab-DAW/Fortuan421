/* ---- v0.7xx (task PW 2): the web engine's worklets rest while 421Brain plays. PW 1 stopped the notes; the tracks' instruments and effects
   still computed silence (the report's live processors: Stereo Imagers, Pro EQ, al-poly, al-venom ...). Now a track 421Brain plays and nothing on
   screen reads from the web engine (pwNeed: the selected track and what flows into it; pwKeep adds the groups, outputs and returns
   they play into) sleeps in the web engine, through the sleeping tracks of
   v0.137/v0.201: unplugged from the mix and its analysers' sinks pulled, so the browser stops pulling its worklets. Playing or stopped. Stays
   awake: armed, recording and monitored tracks (recording keeps working), a track woken by a key, a pad or a preview, the track being changed.
   The master selected, UI.pwRest===false or 421Brain off: the sleeping tracks decide as before (a track wakes within 200 ms, resynced). ---- */
const PWS={n:0};
/* what the needed tracks play into stays awake too: their groups, where their output goes, the returns they send to */
function pwKeep(need){const K=new Set(need),add=t=>{if(!t)return;K.add(String(t.id));try{for(const g of grpAnc(t))K.add(String(g.id))}catch(e){}};
  for(const id of need){const t=S.tracks.find(x=>String(x.id)===id);if(!t)continue;add(t);for(const r in t.sends||{})if(+t.sends[r]>0)add(S.tracks.find(x=>String(x.id)===String(r)));
    let d=null,k=0;try{d=mxDestT(t)}catch(e){}while(d&&k++<16){add(d);try{d=mxDestT(d)}catch(e){d=null}}}
  return K}
function pwSleep(act){PWS.n=0;const need=pwNeed();if(!need)return;const now=performance.now(),keep=pwKeep(need);
  for(const t of S.tracks){if(!act.get(t)||keep.has(String(t.id)))continue;
    if(t.arm||t.rec||(typeof ltMonOn==='function'&&ltMonOn(t))||(typeof CHG!=='undefined'&&CHG&&CHG.t===t))continue;
    if(typeof SLZ==='object'&&(SLZ.wake.get(t.id)||0)>now)continue;
    act.set(t,false);PWS.n++}}
{const _ps=pwStat;pwStat=function(){const r=_ps.apply(this,arguments);try{r.restingTracks=PWS.n;r.asleep=typeof SLP==='object'?SLP.n:0}catch(e){}return r};PW_HOOKS.stat=pwStat}
PW_HOOKS.sleep=()=>PWS.n;
/* ---- end task PW 2 ---- */
