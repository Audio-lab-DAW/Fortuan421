/* task WFX stage 9 (Ilja 15 Dec 2026, 22:15): after "Markers on hits" or "Make markers on all", the hit markers follow the Hit sensitivity:
   lowering it removes the markers of the weaker hits, raising it adds the new ones. A marker the user moved by hand (its beat is no
   longer where it was put, q.hb) stays. c.warp.hf = following; q.hf = placed from a hit. One undo step per slider move. */
function wfxMarkNew(c,before){for(const q of c.warp.pts)if(!before.has(q)&&q.hit){q.hf=1;q.hb=q.b}c.warp.hf=1;WFX.hfs.set(c.id,wzSens(c))}
function wfxFollow(c){if(UI.wfxX===false||!c||!c.warp||!c.warp.on||!c.warp.hf)return;const hs=wzSens(c);if(WFX.hfs.get(c.id)===hs)return;const L=wzSug(c);if(!L)return;
  const now=performance.now();if(now-(WFX.hfT||0)>900)pushUndo();WFX.hfT=now;WFX.hfs.set(c.id,hs);
  const P=c.warp.pts;for(let i=P.length-2;i>=1;i--){const q=P[i];if(q.hf&&Math.abs(q.b-q.hb)<1e-6)P.splice(i,1)}
  const before=new Set(P),u=UNDO.length;wzAddHits(c,L);while(UNDO.length>u)UNDO.pop();wfxMarkNew(c,before);WZ.sel.clear();changed(false);dirty=true}
if(!WFX.hfs)WFX.hfs=new Map();
{const _a=wzAddHits;wzAddHits=function(c,L){if(UI.wfxX===false||!c||!c.warp)return _a.apply(this,arguments);const before=new Set(c.warp.pts),n=_a.apply(this,arguments);if(!WFX.hfIn)wfxMarkNew(c,before);return n}}
{const _hc=wzHpCount;wzHpCount=function(){const r=_hc.apply(this,arguments);try{const c=WZ.c;if(c&&c.warp&&c.warp.hf&&!WFX.hfIn){WFX.hfIn=1;try{wfxFollow(c)}finally{WFX.hfIn=0}}}catch(e){console.error('Fortuan warp follow',e)}return r}}
/* Ilja 22:16: Find hits and Markers on hits are one button split in two (left opens the sensitivity, right puts the markers); the
   panel has only the slider (it moves the markers live after Markers on hits); A/B shows which one you hear, and the clip says so */
{const _p=wzBarPaint;wzBarPaint=function(){const r=_p.apply(this,arguments);try{const b=WZ.bar,c=WZ.c;if(!b||!c||UI.wfxX===false)return r;
  const h=b.querySelector('[data-wz="hits"]'),m=b.querySelector('[data-wz="mk"]');if(h&&m&&!(h.parentNode.classList&&h.parentNode.classList.contains('wfxSp'))){const s=document.createElement('span');s.className='wfxSp';h.before(s);s.append(h,m)}
  const ab=b.querySelector('[data-wz="ab"]');if(ab){const on=!!(c.warp&&c.warp.on),k=on?'b':'a';if(ab.dataset.ab!==k||!ab.classList.contains('wfxAB')){ab.classList.add('wfxAB');ab.classList.remove('on');ab.dataset.ab=k;ab.innerHTML='<span class="wfxA">A original</span><span class="wfxB">B warped</span>';ab.title=on?'You hear B, the warped clip. Click to hear A, the original.':'You hear A, the original clip (warp off). Click to hear B, the warped clip.'}}}catch(e){console.error('Fortuan warp bar',e)}return r}}
{const st=document.createElement('style');st.textContent='#wzBar .wfxSp{display:inline-flex}#wzBar .wfxSp button[data-wz=hits]{border-radius:11px 0 0 11px;border-right-color:rgba(255,255,255,.18)}#wzBar .wfxSp button[data-wz=mk]{border-radius:0 11px 11px 0;border-left:0}#wzBar button.wfxAB{padding:0;display:inline-flex;overflow:hidden}#wzBar button.wfxAB span{padding:3px 9px;color:#8d97ad}#wzBar button.wfxAB[data-ab=a] .wfxA{background:#8fd0ff;color:#0d1420;font-weight:700}#wzBar button.wfxAB[data-ab=b] .wfxB{background:#ffd35a;color:#10121a;font-weight:700}';document.head.appendChild(st)}
{const _d=drawClip;drawClip=function(g,t,c,G,w){const r=_d.apply(this,arguments);try{if(UI.wfxX!==false&&typeof WZ==='object'&&WZ.on&&WZ.c&&c&&(c===WZ.c||c._of===WZ.c)&&c.warp&&!c.warp.on&&G&&G.w>40&&G.h>14){
  g.save();g.globalAlpha=1;g.strokeStyle='#8fd0ff';g.lineWidth=2;g.strokeRect(G.x+1,G.y+1,G.w-2,G.h-2);const tx='A · original (warp off)';g.font='700 11px Inter,Arial,sans-serif';const tw=g.measureText(tx).width+12,x=Math.max(G.x+4,Math.min(G.x+G.w-tw-4,(X0||0)+8)),y=G.y+G.h-20;
  g.fillStyle='#8fd0ff';g.fillRect(x,y,tw,16);g.fillStyle='#0d1420';g.textBaseline='middle';g.fillText(tx,x+6,y+8);g.restore()}}catch(e){}return r}}
/* Ilja 22:18: the warped track's header grows with its lane, like Auto track zoom does for the selected track (lgzHdr), so the
   track list and the lanes stay lined up */
function wfxHdr(){const t=UI.wfxX!==false&&typeof WZ==='object'&&WZ.on&&WZ.t,L=wfxHdr,h=t?lgzTh(t):0,k=t&&h>V.th?t.id+'@'+h:'';
  if(L.k===k&&(!L.el||L.el.isConnected&&L.el.style.getPropertyValue('--th')===h+'px'))return;
  if(L.el&&L.el!==lgzHdr.el){L.el.style.removeProperty('--th');L.el.style.removeProperty('--mh');L.el.classList.remove('lgzbig')}L.el=null;L.k=k;
  if(k&&typeof hdrin!=='undefined'&&hdrin){const el=[...hdrin.children].find(e=>e.classList.contains('hdr')&&e.dataset&&e.dataset.id===String(t.id));
    if(el){el.style.setProperty('--th',h+'px');el.style.setProperty('--mh',Math.max(4,h-7)+'px');el.classList.add('lgzbig');L.el=el}else L.k=null}}
{const _h=lgzHdr;lgzHdr=function(){const r=_h.apply(this,arguments);try{wfxHdr()}catch(e){console.error('Fortuan warp header',e)}return r}}
/* FREEZE FIX (Ilja 22:19): repeats (and linked copies) of a clip in a linked warp group were each a group member of their own, with the
   same offset but another place in the song, so the group sync wrote shifted markers into them and the linked-copy sync copied those
   back (markers moved by whole repeats, endless re-renders of long stems). A group now has one member per warp unit; the other clips of
   that unit get the markers through the linked-copy engine. */
{const _a=wgAll;wgAll=function(g){const L=_a.apply(this,arguments);if(UI.wraX===false||L.length<2)return L;const pick=new Map();
  for(const q of L){const u=wrpUnit(q),p=pick.get(u);if(!p||q===WZ.c||(p!==WZ.c&&q.start<p.start))pick.set(u,q)}return L.filter(q=>pick.get(wrpUnit(q))===q)}}
/* a repeat that changed leads through its unit's group member (never derives the group from another place in the song) */
{const _s=wgSyncFrom;wgSyncFrom=function(L){if(UI.wraX!==false&&L&&L.wg){const M=wgMembers(L);if(!M.includes(L)){const r=M.find(q=>wrpUnit(q)===wrpUnit(L));if(!r)return 0;
  if(L.warp&&wzSig(r.warp)!==wzSig(L.warp))r.warp=JSON.parse(JSON.stringify(L.warp));return _s.call(this,r)}}return _s.apply(this,arguments)}}
/* on load (a new song object) nothing is synced: the group's state is only recorded, and repeats that disagree are put back in line
   from the one that starts at the clip's start (songs saved with the shifted markers of the bug above) */
function wfxUnitFix(){const U=new Map();for(const t of S.tracks)for(const q of t.clips)if(!q.notes&&q.link&&q.warp&&Array.isArray(q.warp.pts)&&q.warp.pts.length>1){const u=wrpUnit(q);let a=U.get(u);if(!a)U.set(u,a=[]);a.push(q)}let n=0;
  for(const L of U.values()){if(L.length<2)continue;const sg=L.map(q=>wzSig(q.warp));if(sg.every(x=>x===sg[0]))continue;const ok=L.filter(q=>Math.abs(q.warp.pts[0].b)<1e-6&&Math.abs(q.warp.pts[0].s)<1e-6).sort((a,b)=>a.start-b.start);const ref=ok[0]||L[0];
    for(const q of L)if(q!==ref&&wzSig(q.warp)!==wzSig(ref.warp)){q.warp=JSON.parse(JSON.stringify(ref.warp));n++}}return n}
{const _w=wgSync;wgSync=function(){if(UI.wraX!==false&&S&&WG.S!==S){WG.S=S;try{if(wfxUnitFix())dirty=true}catch(e){console.error('Fortuan warp load',e)}WG.mute++;try{return _w.apply(this,arguments)}finally{WG.mute--}}return _w.apply(this,arguments)}}
/* safety net: at most 12 renders of one clip (or its repeats) in 10 s; more means something keeps changing it, so it waits */
{const _r=warpRun;warpRun=function(c){if(UI.wraX!==false&&c&&c.warp&&c.warp.on&&!WARPBUF.has(warpKey(c))&&!WARPQ.jobs.has(warpKey(c))){const u=wfxU(c),now=performance.now();let a=WFX.rl.get(u);if(!a)WFX.rl.set(u,a=[]);
  while(a.length&&now-a[0]>10000)a.shift();if(a.length>=12){if(!WFX.rlw){WFX.rlw=1;console.warn('Fortuan warp: too many renders of one clip, waiting')}return}a.push(now)}return _r.apply(this,arguments)}}
if(!WFX.rl)WFX.rl=new Map();
