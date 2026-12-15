/* R4: a clip has at most one render in the worker. An edit made meanwhile waits (only the newest state, the key is read when it is sent);
   when the render is back the waiting one goes at once. A job that never answered is forgotten after 60 s. */
function wfxRunning(id){const r=WFX.run.get(id);if(!r)return false;if(performance.now()-r.t>60000){WFX.run.delete(id);return false}return true}
function wfxClip(id){for(const t of S.tracks)for(const q of t.clips)if(q.id===id)return q;return null}
function wfxDone(d){const r=d.cid!=null&&WFX.run.get(d.cid);if(r&&r.id===d.id){WFX.run.delete(d.cid);if(WFX.wait.delete(d.cid)){const c=wfxClip(d.cid);if(c&&c.warp&&c.warp.on&&!c.notes)warpRun(c)}}if(!WFX.run.size)wfxFlush()}
/* hits of the clips around the opened one: asked for only when no render is running */
function wfxFlush(){if(!WFX.nb.size||WFX.run.size)return;const L=[...WFX.nb];WFX.nb.clear();for(const q of L)try{wrpOns(q)}catch(e){}}
/* the view was opened and closed with nothing edited: warp was off before and only the two end markers are there */
function wfxUntouched(o,w){let a=null;try{a=JSON.parse(o)}catch(e){return false}if(a&&a.on)return false;return !!(w&&Array.isArray(w.pts)&&w.pts.length<=2&&(!a||!a.pts||a.pts.length<=2))}
/* R5: a right press on a marker line removes it at once (no range-drag test, no 450 ms block); several picked markers go together */
addEventListener('pointerdown',e=>{if(UI.wfxX===false||e.target!==arr||e.button!==2)return;const{x,y}=arrPt(e);if(y<AY||x<X0)return;const H=arrHit(x,y);if(!H.c||H.zone!=='wm'||!H.c.warp)return;
  const c=H.c,q=c.warp.pts[H.pt];e.preventDefault();e.stopImmediatePropagation();WFX.eat=performance.now();
  if(typeof WZ==='object'&&WZ.on&&WZ.c===c&&WZ.sel.size>1&&WZ.sel.has(q)){wzSelDel(c);return}pushUndo();wfxDelAt(c,H.G,H.pt);if(typeof WZ==='object')WZ.sel.delete(q);changed(false);dirty=true},true);
addEventListener('contextmenu',e=>{if(e.target===arr&&WFX.eat&&performance.now()-WFX.eat<1000){WFX.eat=0;e.preventDefault();e.stopImmediatePropagation()}},true);
/* other left-click tools (Scissors, Glue, Fade, ...) do nothing on the clip open in the warp view: it behaves as with the pointer */
{const _la=lgtAct;lgtAct=function(tool,e,x,y){if(UI.wfxX!==false&&typeof WZ==='object'&&WZ.on&&WZ.c&&tool!=='warp'&&x>=WZ.xa&&x<=WZ.xb){try{if(arrHit(x,y).c===WZ.c)return false}catch(_){}}return _la.apply(this,arguments)}}
