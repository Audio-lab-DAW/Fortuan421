/* ===== task CUL 4 (Ilja, 14 Dec 2026: "let's add some extra culling"): automation playback is not a song edit =====
   paApply (automation moving knobs while playing) called changed(false) on every step. changed() is the song-edit signal: besides the value
   refreshes it also re-fingerprinted the whole song for the Map (mapSchedule -> mapEstimate/mpqHashes/mapHash 30 ms later), rebuilt the
   glass engine's scene of every track (UVX.ver++ -> gleBuild/uvXBuild), and rescanned warped clips and crossfades (warpSync, xfadeSync).
   None of those depend on knob values. Now, inside paApply's changed(false), those four are skipped; everything that follows values
   (engine knobs, Push and controller screens, worklet parameters, the save timer) still runs. The Map gets one mapSchedule after Stop.
   Also: knobs in track header rows scrolled out of view are not repainted while automation moves them; a row that comes into view
   repaints its knobs whose value differs from what they show (the same check MGL's mglPaintAuto uses).
   UI.culPa=false = old behaviour (UI.culX=false switches off all culling). */
const CULPA={on:0,d:0};
function culPaOn(){return CULPA.on&&UI.culPa!==false&&UI.culX!==false}
{const _p=paApply;paApply=function(){CULPA.on=1;try{return _p.apply(this,arguments)}finally{CULPA.on=0}}}
{const _c=changed;changed=function(struct){if(!struct&&culPaOn()){const v=UVX.ver;CULPA.d=1;try{return _c.apply(this,arguments)}finally{UVX.ver=v}}return _c.apply(this,arguments)}}
{const _m=mapSchedule;mapSchedule=function(){if(culPaOn())return;return _m.apply(this,arguments)}}
{const _w=warpSync;warpSync=function(){if(culPaOn())return;return _w.apply(this,arguments)}}
{const _x=xfadeSync;xfadeSync=function(){if(culPaOn())return;return _x.apply(this,arguments)}}
function culPaTail(){if(CULPA.d&&!play.on){CULPA.d=0;try{mapSchedule()}catch(e){}}}
/* knobs of rows out of view */
function culKnobRow(h){if(typeof CT==='undefined'||typeof paintCtl!=='function')return;for(const el of h.querySelectorAll('[data-c]')){const C=CT.get(el.dataset.c);if(!C)continue;let v;try{v=C.get()}catch(e){continue}if(v!==el._mglV)paintCtl(el)}}
{const _a=mglPaintAuto;mglPaintAuto=function(){let off=false;try{off=UI.mglPa===false||UI.culPa===false||UI.culX===false}catch(e){}if(off)return _a.apply(this,arguments);
  for(const el of document.querySelectorAll('[data-c]')){MGLP.all++;let h=el._culH;if(h===undefined)h=el._culH=el.closest('#hdrin .hdr')||null;if(h&&CUL.v.get(h)===false)continue;/* off screen: painted when it comes into view */
    const C=CT.get(el.dataset.c);if(!C)continue;let v;try{v=C.get()}catch(e){continue}if(v===el._mglV)continue;MGLP.n++;paintCtl(el)}}}
/* ===== end of task CUL 4 ===== */
