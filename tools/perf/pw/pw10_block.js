/* ---- v0.7xx (task PW 10): Play no longer wakes a resting web engine. Since PW 9 the web AudioContext rests while stopped; pressing
   Play then woke it twice over: the pointerdown or key that pressed Play (PW 9's input wake) and start()'s ctx.resume() (PW 2c), and
   'count' (the first 0.6 s of the pass Play started) plus the 3 s 'woken' hold kept it running about 3.6 s for every Play, with its
   worklets rendering silence beside 421Thalamus. Now a Play gesture (a left click on the Play button, Space outside a text field or
   button) does not wake it, and start() made within 1.5 s of that gesture keeps it resting: resume() does nothing while start() runs,
   the 0.6 s 'count' window is dropped for that pass, and right after start() pwcWhy() decides as on every tick (a reason, say an armed
   audio track or the click without the engine's, wakes it at once, before a note is due). Count-in on, a Play started any other way
   (record, the ruler, a script), UI.pwPlay===false or 421Thalamus off: as before. pwStat().playQuiet counts the quiet Plays. ---- */
const PWP={g:-1e9,n:0,quiet:0,woke:0};
function pwpGo(e){if(!PWZ.on||play.on||UI.pwPlay===false||UI.countIn||!pwOn())return false;const t=e.target;
  if(e.type==='pointerdown')return e.button===0&&!!(t&&t.closest&&t.closest('#bPlay'));
  if(e.key!==' '||e.repeat||e.altKey||e.ctrlKey||e.metaKey||e.shiftKey)return false;
  return!(t&&t.closest&&t.closest('input,select,textarea,button,[contenteditable=""],[contenteditable="true"],.zpb,.zt'))}
function pwpAct(e){try{if(pwpGo(e)){PWI.act=performance.now();PWP.g=PWI.act;return}}catch(err){}pwiAct(e)}
for(const e of['pointerdown','keydown']){window.removeEventListener(e,pwiAct,{capture:true});window.addEventListener(e,pwpAct,{capture:true,passive:true})}
{const _st=start;start=function(){const c=PWZ.c;
  if(!(PWZ.on&&c===ctx&&!play.on&&UI.pwPlay!==false&&!UI.countIn&&pwOn()&&performance.now()-PWP.g<1500&&c.hasOwnProperty('resume')))return _st.apply(this,arguments);
  PWP.g=-1e9;const own=c.resume,stub=function(){return Promise.resolve()};c.resume=stub;
  try{return _st.apply(this,arguments)}finally{if(c.hasOwnProperty('resume')&&c.resume===stub)c.resume=own;PWP.n++;
    if(PWZ.on){PWZ.p1=-1;const why=pwcWhy();if(why&&why!=='woken'){PWP.woke++;pwWake(why)}else PWP.quiet++}}}}
{const _ps=pwStat;pwStat=function(){const r=_ps.apply(this,arguments);try{r.playQuiet=PWP.quiet;r.playWoke=PWP.woke}catch(e){}return r};PW_HOOKS.stat=pwStat}
PW_HOOKS.play=()=>({plays:PWP.n,quiet:PWP.quiet,woke:PWP.woke});
/* ---- end task PW 10 ---- */
