/* ===== task BMA2 (14 Dec 2026, Ilja: "just finish everything on your own"): Lightest leftovers on slow machines.
   While frames come late in Lightest (more than 20 % late in the last seconds of the frame cap's window) and a song plays:
   1. the background freeze renders (bgfRender) and the render-ahead windows (ltLpRender) wait; they run as before when stopped or when frames are even.
      A render-ahead window waits at most 3 s (then goes on), so a track that must be released or rendered never waits for ever.
   2. stereoscope tweens (the in-between frames of sseFrame) and the header meters' peak-mark colour pass run at most 30 a second; level bars stay every frame.
   UI.bma2=false: old behaviour. ===== */
const BMA2={sh:0,shT:-1e9,w:0,pk:0};
function bma2Lite(){try{return UI.bma2!==false&&UI.bmaLf!==false&&pmEff()===0}catch(e){return false}}
function bma2Late(){try{if(!bma2Lite()||!play.on)return false;const n=performance.now(),D=PR3D;if(D.cnt>=8&&D.late/D.cnt>.2)return true;return n-BMA2.shT<3000&&BMA2.sh>.2}catch(e){return false}}
try{const _g=pr3DynGate;pr3DynGate=function(now){const D=PR3D,c=D.cnt,l=D.late,r=_g.apply(this,arguments);try{if(c>=8&&D.cnt===0){BMA2.sh=l/c;BMA2.shT=performance.now()}}catch(e){}return r};try{Object.defineProperty(pr3DynGate,'name',{value:'pr3DynGate'})}catch(e){}}catch(e){}
/* 1. renders wait while frames are late */
try{const _b=bgfTick;bgfTick=function(){if(!BGF.busy&&bma2Late()){BGF.busy=true;try{return _b.apply(this,arguments)}finally{BGF.busy=false}}return _b.apply(this,arguments)};try{Object.defineProperty(bgfTick,'name',{value:'bgfTick'})}catch(e){}}catch(e){}
try{const _l=ltLpRender;ltLpRender=async function(t,s,e,sr){const p=LTRA.lp;if(bma2Late()){const t0=performance.now();while(bma2Late()&&performance.now()-t0<3000&&play.on&&LTRA.lp===p)await new Promise(r=>setTimeout(r,100));if(!play.on||LTRA.lp!==p)return null}return _l.apply(this,arguments)};try{Object.defineProperty(ltLpRender,'name',{value:'ltLpRender'})}catch(e){}}catch(e){}
/* 2. stereoscope tweens and peak-mark colour at most 30 a second */
try{const _t=sseTween;sseTween=function(){if(bma2Lite())return;return _t.apply(this,arguments)};try{Object.defineProperty(sseTween,'name',{value:'sseTween'})}catch(e){}}catch(e){}
try{const _m=mPk;mPk=function(b,db){if(bma2Lite()&&b._u&&b._u.isConnected){const n=performance.now();if(db>=b._pv||n-b._pt>mtrHold()){b._pv=db;b._pt=n}if(n-(b._mkT||0)<31)return;b._mkT=n}return _m.apply(this,arguments)};try{Object.defineProperty(mPk,'name',{value:'mPk'})}catch(e){}}catch(e){}
/* ===== end of task BMA2 ===== */
