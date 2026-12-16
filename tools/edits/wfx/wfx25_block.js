/* task WFX stage 25 (Ilja 16 Dec 2026, 02:45): zooming in the warp view is the normal picture zoom, time and track height together, like
   everywhere else (it was time only, so the tall warped track stayed the same and looked squished against the rest). Every row keeps its
   proportion: the warped track (and a linked stack's tracks) grow and shrink with the zoom, and the view crops them, never squeezes them.
   With the Ableton zoom style (Settings > Zoom and playhead) Ctrl/Cmd still zooms time only. Off: UI.wfxPz=false. */
{const _oz=ovzZoom;ovzZoom=function(z,th,fx,fy,beat,row){
  if(UI.wfxPz===false||UI.wfxX===false||typeof WZ!=='object'||!WZ.on||!(fx!==1&&Math.abs(fx-fy)<1e-9))return _oz.apply(this,arguments);
  const t0=V.th,y0=V.y,py=row*t0-y0,f=ovzWarpF(fx);if(f===1)return;OVW.limT=0;OVW.acc=0;
  z.call(th,f,f,beat,row);const k=V.th/t0;if(Math.abs(k-1)<1e-6)return;
  if(WFX.th){WFX.thF=(WFX.thF||WFX.th)*k;WFX.th=Math.round(WFX.thF)}
  if(typeof WGM==='object'&&WGM.tr){WGM.hF=(WGM.hF||WGM.h)*k;WGM.oF=(WGM.oF||WGM.ho)*k;WGM.h=Math.round(WGM.hF);WGM.ho=Math.max(8,Math.round(WGM.oF))}
  try{layoutRows()}catch(e){}V.y=(y0+py)*k-py;clampV();try{if(typeof wgmHdr==='function'&&WGM.tr)wgmHdr();wfxHdr()}catch(e){}dirty=true}}
/* a fresh layout (opening, switching, undo) starts the float sizes again */
{const _e=wzEnter;wzEnter=function(){if(!WZ.on)WFX.th0=V.th;WFX.thF=0;if(typeof WGM==='object'){WGM.hF=0;WGM.oF=0}return _e.apply(this,arguments)}}
{const _l=wgmLay;wgmLay=function(){WGM.hF=0;WGM.oF=0;return _l.apply(this,arguments)}}
/* leaving gives back the track height the view had before opening, as it gives back time and scroll */
{const _l=wzLeave;wzLeave=function(){const was=WZ.on,t=WFX.th0;const r=_l.apply(this,arguments);try{if(was&&!WZ.on&&t>0&&V.th!==t&&UI.wfxPz!==false){V.th=t;try{layoutRows()}catch(e){}clampV();dirty=true}}catch(e){}WFX.th0=0;return r}}
if(window.WZ_HOOKS)Object.assign(window.WZ_HOOKS,{enter:wzEnter,leave:wzLeave});
/* ===== end task WFX stage 25 ===== */
