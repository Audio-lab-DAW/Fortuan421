/* task WFX stage 23 (Ilja 16 Dec 2026, 01:52): "When you're in warp mode and you want to move around by grabbing the arrangement, it goes out of warp. So it
   should stay in warp unless you press the X button or you press escape." Measured: a press beside the warped clip (on its own row, left or right of it)
   went through wzSide and closed the view when it found no audio clip there. Now a press on empty space keeps the view open (grab and move as usual);
   a press on another audio clip still switches to it. Only ✕ and Escape (or the warp key) leave. Off: UI.wfxX=false. */
{const _s=wzSide;wzSide=function(e,x,y){if(UI.wfxX===false)return _s.apply(this,arguments);const s=x<WZ.xa?'L':'R',v=WZ[s];let H=null;if(v&&!WZ.id){const sv={x:V.x,ppb:V.ppb};V.x=v.x;V.ppb=v.ppb;WZ.inSide=1;try{H=arrHit(x,y)}finally{V.x=sv.x;V.ppb=sv.ppb;WZ.inSide=0}}else{try{H=arrHit(x,y)}catch(er){}}
  if(H&&H.c&&H.c!==WZ.c&&!H.c.notes&&H.c.buf){wzEnter(H.c);dirty=true;return}if(e&&e.clientX!=null)WFX.pan={x0:e.clientX,y0:e.clientY,vx:V.x,vy:V.y}}}
/* a grab beside the clip moves the arrangement like everywhere else, warp view open */
addEventListener('pointermove',e=>{const P=WFX.pan;if(!P)return;if(!(e.buttons&1)){WFX.pan=null;return}const z=ZOOM||1;V.x=P.vx-(e.clientX-P.x0)/z/V.ppb;V.y=Math.max(0,P.vy-(e.clientY-P.y0)/z);WZ.vx=V.x;WZ.pm=V.ppb;try{const c=WZ.c,i=wzTrackOf(c);if(i>=0){const G=clipGeom(i,c);WZ.xa=G.x;WZ.xb=G.x+G.w;if(WZ.sv){WZ.sv.x=V.x;WZ.sv.ppb=V.ppb}}}catch(er){}try{clampV()}catch(er){}UVT&&(UVT.force=1);dirty=true;e.stopImmediatePropagation()},true);
addEventListener('pointerup',()=>{WFX.pan=null},true);
/* the fitted warp view no longer snaps the scroll back to the clip: moving the arrangement is kept, the clip's edges follow */
{const _cv=clampV;clampV=function(){if(UI.wfxX!==false&&WZ.on&&WZ.id&&!WZ.inSide&&WZ.c&&Math.abs(arrW-WZ.aw)<=.5&&WZ.cs===WZ.c.start+'|'+WZ.c.len){WZ.vx=V.x;WZ.pm=V.ppb;if(WZ.sv){WZ.sv.x=V.x;WZ.sv.ppb=V.ppb}
  const r=_cv.apply(this,arguments);try{const c=WZ.c,i=wzTrackOf(c);if(i>=0){const G=clipGeom(i,c);WZ.xa=G.x;WZ.xb=G.x+G.w}}catch(e){}return r}return _cv.apply(this,arguments)}}
