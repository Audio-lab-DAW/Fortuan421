 /* track grab (task TGF): grab a track by its number strip, picture, name or any empty spot and move it: the others glide out of the way.
    Dropped inside a group's range it joins that group (plays through its bus), outside it leaves. A group moves with its tracks. Pull it over the other project to copy it there. */
 let td=null;
 hdrin.addEventListener('pointerdown',e=>{if(e.button!==0||e.altKey||e.metaKey||e.ctrlKey||e.shiftKey)return;const h=e.target.closest&&e.target.closest('.hdr');if(!h||!tgGrabOk(e.target,h))return;if(!trkById(h.dataset.id))return;td={id:h.dataset.id,x0:e.clientX,y0:e.clientY,go:false,out:false}});
 addEventListener('pointermove',e=>{if(!td)return;if(!td.go){if(Math.hypot(e.clientX-td.x0,e.clientY-td.y0)<6)return;td.go=true;pushUndo();tgDragStart(td,e)}
   const t=trkById(td.id);if(!t)return;
   if(xAny()&&outOf(e)){if(!td.out){td.out=true;tgDragEnd(td,false);TG.drag=null}xMove(e,()=>xTrackPk(t));return}
   if(XD.on)xEnd(e,false);if(td.out){td.out=false;tgDragStart(td,e)}
   tgDragMove(td,e)});
 const tgUp=(e,cancel)=>{if(!td)return;const T=td;td=null;if(!T.go)return;
   if(XD.on){if(!T.out)tgDragEnd(T,false);UNDO.pop();xEnd(e,true);return}
   if(T.out){UNDO.pop();return}
   if(!tgDragEnd(T,!cancel)&&cancel)UNDO.pop()};
 addEventListener('pointerup',e=>tgUp(e,false));addEventListener('pointercancel',e=>tgUp(e,true));
