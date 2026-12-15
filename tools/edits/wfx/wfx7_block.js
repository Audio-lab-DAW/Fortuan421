/* task WFX stage 7 (Ilja 15 Dec 2026, 20:56-21:11; audit docs/warp/warp-repeats-audit.md, PR 798). A chain of repeats (task CRP) and
   linked copies (task LK) are ONE warp unit: one set of markers, one draft, one render, one view. wrpUnit(c) = the link for a linked
   audio clip, else the clip id. Fixes: the live drag preview shows on every repeat (C1), a click on another repeat inside the warp view
   switches without parking the edit (C3), a draft is found from any repeat (C3), the last render is shown on every repeat while the next
   one is made (C2), one running and one waiting render per unit (C4), a picked chain is not also made a linked warp group (C5), the open
   clip is copied to the others at once (6). Also (Ilja 21:11): opening warp makes the warped track taller once, steady while working,
   back on close. Off switch for the unit rule: UI.wraX=false. */
if(!WFX.ru)WFX.ru=new Map();
function wrpUnit(c){if(!c)return null;const o=c._of||c;return UI.wraX!==false&&!o.notes&&o.link?'u'+o.link:o.id}
function wfxU(c){return UI.wraX!==false?wrpUnit(c):c.id}
function wraMates(c){const u=wrpUnit(c),a=[];if(!u)return a;for(const t of S.tracks)for(const q of t.clips)if(!q.notes&&wrpUnit(q)===u)a.push(q);return a}
function wzIs(c){return !!(c&&typeof WZ==='object'&&WZ.on&&WZ.c&&(c===WZ.c||c._of===WZ.c||UI.wraX!==false&&wrpUnit(c)===wrpUnit(WZ.c)))}
function wfxUClip(u){for(const t of S.tracks)for(const q of t.clips)if(q.id===u||wrpUnit(q)===u)return q;return null}
/* C1: every repeat of the open unit draws the open clip's live preview during a drag */
{const _sv=srcView;srcView=function(c){if(c&&c!==WZ.c&&WZ.dr&&WZ.pvOn&&wzIs(c)&&c.warp&&c.warp.on&&WZ.c.warp&&wzSig(c.warp)!==wzSig(WZ.c.warp))return srcView(WZ.c);
  if(c&&c._of===WZ.c&&WZ.on)return srcView(WZ.c);return _sv.apply(this,arguments)}}
/* the drag's fast redraw box covers the visible repeats of the open clip's chain on its track */
function wraFastG(){const c=WZ.c,G=WZ.G;if(UI.wraX===false||!c||!G||!c.rg)return null;const i=wzTrackOf(c),t=S.tracks[i];if(!t)return null;let a=G.x,z=G.x+G.w;
  for(const q of crpChain(t,c)){if(q===c)continue;const g=clipGeom(i,q);if(!g)continue;a=Math.min(a,g.x);z=Math.max(z,g.x+g.w)}a=Math.max(a,X0);z=Math.min(z,X0+arrW);return z>a&&(a<G.x||z>G.x+G.w)?{x:a,y:G.y,w:z-a,h:G.h,wa:X0,wb:X0+arrW}:null}
/* C3: another clip of the same unit becomes the edited one without closing or parking; its draft and baseline move with it */
function wraMove(a,b){if(!a||!b||a===b)return;for(const M of [WZ.org,WZ.dft])if(M.has(a.id)&&!M.has(b.id)){M.set(b.id,M.get(a.id));M.delete(a.id)}}
{const _e=wzEnter;wzEnter=function(c){if(UI.wraX===false||!c||c.notes||!WZ.on||!WZ.c||c===WZ.c||wrpUnit(c)!==wrpUnit(WZ.c)||wzTrackOf(c)<0)return _e.apply(this,arguments);
  const o=WZ.c;wraMove(o,c);if(o.warp&&wzSig(c.warp)!==wzSig(o.warp))c.warp=JSON.parse(JSON.stringify(o.warp));
  WZ.c=c;WZ.t=S.tracks[wzTrackOf(c)]||null;selC=c.id;WZ.sel.clear();WZ.hsel.clear();WZ.sgK='';WZ.sk='';WZ.oc=null;try{wzHpClose()}catch(e){}
  if(c.start<V.x||c.start+c.len>V.x+arrW/V.ppb)V.x=Math.max(0,c.start-arrW*.04/V.ppb);try{wzTall(c)}catch(e){}
  WZ.bk='';try{wzBarPaint()}catch(e){}UVT.force=1;dirty=true;return true}}
/* opening again on any clip of the unit finds the draft left on another one */
{const _b=wzBegin;wzBegin=function(c){if(UI.wraX!==false&&c&&!c.notes&&!WZ.dft.has(c.id)){const u=wrpUnit(c);for(const id of [...WZ.dft.keys()]){if(id===c.id)continue;const q=wzClipById(id);if(q&&wrpUnit(q)===u){wraMove(q,c);break}}}return _b.apply(this,arguments)}}
/* C2: the last render is kept for every clip of the unit (repeats keep the previous warp while the next render is made) */
{const _wd=warpDone;warpDone=function(e){const r=_wd.apply(this,arguments);try{const d=e&&e.data;if(UI.wraX!==false&&d&&d.t!=='ons'&&d.cid!=null){const W=WRPLAST.get(d.cid),c=W&&wzClipById(d.cid);
  if(c)for(const q of wraMates(c))if(q!==c){WRPLAST.delete(q.id);WRPLAST.set(q.id,W)}}}catch(er){console.error('Fortuan warp repeats',er)}return r}}
/* C5: a picked chain (or linked copies) counts as one clip when several picked clips become a linked warp group */
{const _p=wgPicked;wgPicked=function(c){const L=_p.apply(this,arguments);if(UI.wraX===false||!L.length)return L;const seen=new Set([wrpUnit(c)]),out=[c];
  for(const q of L){if(q===c)continue;const u=wrpUnit(q);if(seen.has(u))continue;seen.add(u);out.push(q)}return out.length>1?out:[]}}
/* (Ilja 21:11) "it also needs to zoom in height": the warped track is made taller once on opening; it stays that height while working */
function wfxTallH(b){if(UI.wfxTall===false)return b;return Math.max(b,Math.round(Math.min(Math.max(V.th*2.2,240),Math.max(V.th,(laneH>0?laneH:600)*.55),440)))}
/* the picture cache of the other repeats knows the open clip's markers during a drag (else they keep their cached picture) */
{const _s=clipSig;clipSig=function(t,c){const r=_s.apply(this,arguments);try{if(UI.wraX!==false&&WZ.on&&WZ.c&&c&&c!==WZ.c&&WZ.pvOn&&ad&&wzIs(c))return r+'|wra'+WZ.c.warp.pts.map(q=>q.b.toFixed(4)).join(',')}catch(e){}return r}}
