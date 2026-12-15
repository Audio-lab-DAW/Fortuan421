/* ===== task MXF (Ilja, 15 Dec 2026: "I thought we already did the fewer visible strips for the mixer. And I think effects list drawn
   once"). What was checked (headless, Heavy song, 64 tracks, Mixer open, playing):
   - The effects lists were already drawn once: their strips are repainted 0 times a second while playing (only the level meters and
     the master are); their screen light is worked out only when a list changes (task MXO 4). Nothing more to do there.
   - "Fewer visible strips" was half done: task MXO put off-screen strips to sleep for the browser (no style, layout or paint), but the
     app itself still drew their pictures (on every second frame) and wrote their level bars on every frame, because the Mixer's own
     off-screen test (CVIS) was never filled in for its pictures. Now:
   1. Sleeping strips are skipped by the Mixer's drawing (their picture keeps its history, as an off-screen strip always did) and by
      the fast level bars. UI.mxfSleep=false = as before.
   2. LSP_HOOKS.touch(el) (one room relit) threw "UI is not defined" inside the light engine, so the relights asked for by an automated
      fader coming to rest, by the Mixer button's clip flash and by strips waking up never happened. Fixed (the light engine reads
      window.LSP_TOUCH_OLD / LSP_TOUCH_ALL). UI.mxfTouch=false = as before (nothing relit).
   1b. Knobs and faders in sleeping strips that automation moves are no longer repainted (the value engine's automation pass already
      skips track headers scrolled out of view); a strip that wakes is repainted once. UI.mxfCtl=false = as before.
   3. An automated fader (not held) that relights the Mixer no longer also starts the light engine's second pass half a second later
      (it doubled the Mixer relights while automation plays); the rest pass of task OMT places the final light. UI.mxfLate=false.
   UI.mxfX=false = all of task MXF off. Counters: MXF_HOOKS.n(). */
const MXF={n:{sleepCv:0,wakePaint:0,ctlSkip:0,barRun:0,barSkip:0,lateCut:0},sk:'',sv:null,aw:null};
function mxfOn(k){return UI.mxfX!==false&&(!k||UI['mxf'+k]!==false)}
/* which Mixer pictures belong to sleeping strips: marked not visible for drawMixer's off-screen path; MXF.aw = the awake ones */
function mxfSync(){if(!MXV)return null;const on=mxfOn('Sleep')&&mxoOn()&&mxoOn('Cull'),sig=MXV.length+'|'+(MXO.n.sleep+MXO.n.wake)+'|'+on;
  if(MXF.sk===sig&&MXF.sv===MXV)return MXF.aw;MXF.sk=sig;MXF.sv=MXV;const aw=[];let n=0;
  for(const cv of MXV){const st=cv.closest('.mx'),sl=on&&!!st&&st.classList.contains('mxoOff');if(sl){CVIS.set(cv,false);cv._mxfS=1;n++}else{if(cv._mxfS){CVIS.delete(cv);cv._mxfS=0;if(st&&mxfOn('Ctl'))try{paintAll(st);MXF.n.wakePaint++}catch(e){}}aw.push(cv)}}
  MXF.n.sleepCv=n;MXF.aw=aw;return aw}
{const _d=drawMixer;drawMixer=function(){try{mxfSync()}catch(e){console.error('task MXF',e)}return _d.apply(this,arguments)};if(window.drawMixer===_d)window.drawMixer=drawMixer}
{const _p=pr3FastBars;pr3FastBars=function(){let aw=null;try{aw=mxfSync()}catch(e){}if(!aw||!MXV||aw.length===MXV.length){MXF.n.barRun++;return _p.apply(this,arguments)}
  const all=MXV;MXF.n.barSkip++;MXV=aw;try{return _p.apply(this,arguments)}finally{if(MXV===aw)MXV=all}};if(window.pr3FastBars===_p)window.pr3FastBars=pr3FastBars}
/* 1b: automation repaints of controls in sleeping strips */
{const _v=veCulled;veCulled=function(el){if(_v.apply(this,arguments))return true;if(!mxfOn('Ctl'))return false;let s=el._mxfSt;if(s===undefined||(s&&!s.isConnected))s=el._mxfSt=el.closest('#mixWin .mx[data-id]')||null;
  if(s&&s.classList.contains('mxoOff')){MXF.n.ctlSkip++;return true}return false};if(window.veCulled===_v)window.veCulled=veCulled}
/* 2: the light engine's one-room relight */
try{Object.defineProperty(window,'LSP_TOUCH_OLD',{configurable:true,get:()=>!mxfOn('Touch')});Object.defineProperty(window,'LSP_TOUCH_ALL',{configurable:true,get:()=>UI.omtLsp===false})}catch(e){}
/* 3: an automated fader's relight without the second pass */
{const _k=omtCapSkip;omtCapSkip=function(el,room){const was=!!(room&&room.late),v=_k.apply(this,arguments);
  if(v===false&&room&&!was&&mxfOn('Late')&&!lfMxDrag&&el&&el.closest&&el.closest('#mixWin'))queueMicrotask(()=>{if(room.late){room.late=false;MXF.n.lateCut++}});return v};if(window.omtCapSkip===_k)window.omtCapSkip=omtCapSkip}
window.MXF_HOOKS={n:()=>Object.assign({},MXF.n,{awake:MXF.aw?MXF.aw.length:-1,all:MXV?MXV.length:-1}),sync:mxfSync};
/* ===== end of task MXF ===== */
