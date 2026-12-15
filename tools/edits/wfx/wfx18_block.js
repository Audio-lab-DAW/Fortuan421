/* task WFX stage 18 (Ilja 15 Dec 2026, 23:09): "sometimes it flashes just a different shape wave file, or it flashes the zoom to make the waves higher".
   Cause (measured headless, one frame after each Sensitivity step): a fresh render's loudness picture (dsBands) is worked out a frame or two later; until
   then the clip drew raw peaks (spiky, taller) and lgqPeak read 0, so the quiet-clip zoom made the waves higher for that frame. Now, while drawing, a warped
   clip whose new render has no loudness picture yet keeps showing the last render that has one (the picture is started at once). Off: UI.wfxX=false. */
const WFXOKV=new Map();
function wfxBandsOk(V0){if(!V0||!V0.peaks)return false;const e=dsBandMap().get(V0.peaks);return !!(e&&e.ok)}
{const _d=drawClip;drawClip=function(){WFX.drw=(WFX.drw||0)+1;try{return _d.apply(this,arguments)}finally{WFX.drw--}}}
{const _l=lgqPeak;lgqPeak=function(){WFX.drw=(WFX.drw||0)+1;try{return _l.apply(this,arguments)}finally{WFX.drw--}}}
{const _s=srcView;srcView=function(c){const r=_s.apply(this,arguments);try{if(UI.wfxX===false||!WFX.drw||!r||!c||!c.warp||!c.warp.on||(typeof WZ==="object"&&r===WZ.pvV))return r;
  if(wfxBandsOk(r)){WFXOKV.set(c.id,r);if(WFXOKV.size>96)WFXOKV.delete(WFXOKV.keys().next().value);return r}
  dsBands(r);const o=WFXOKV.get(c.id);if(o&&o!==r&&wfxBandsOk(o)){dirty=true;return o}}catch(e){}return r}}
