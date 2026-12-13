/* vVERSION (task WG, Ilja 13 Dec 2026, 20:09 + 20:28: "Stay linked until Unlink"): warp several audio clips together, like Logic's phase-locked groups.
   Pick several audio clips and press W (or Warp in the clip menu); in the warp view ⌘/Ctrl-click another clip adds it (or takes it out), a plain click still
   switches. The clips share ONE set of markers in song time: the clip that is open is edited as always, and every other clip of the group gets the same
   markers, mapped through its own place in the recording (c.wg.o = where its source sits against the others, measured once from the unwarped clips),
   so the clips stay in phase. A marker outside a clip's audio is left out for that clip. The bottom rail shows the hits of all the clips merged; a star on
   one clip makes only its hits count (Find hits, Quantize). Apply and the drafts cover the whole group. The link is kept on the clips (c.wg = {g, o, r})
   until Unlink. Each clip is still rendered once by the warp worker (nothing new in the engines).
   No loop, timer, canvas or observer of its own: syncing runs inside changed(), drawing inside the warp view's own drawing. UI.wgX=false: off. */
const WG={mute:0,tr:null,last:new Map(),hk:'',hv:null};
function wgOk(){return UI.wgX!==false&&wzOk()}
function wgAudio(q){return !!(q&&!q.notes&&q.buf)}
function wgAll(g){const out=[];if(!g)return out;for(const t of S.tracks)for(const q of t.clips)if(q.wg&&q.wg.g===g&&wgAudio(q))out.push(q);return out}
function wgMembers(c){return c&&c.wg?wgAll(c.wg.g):[]}
function wgOn(){return WZ.on&&WZ.c&&WZ.c.wg&&wgOk()&&wzTrackOf(WZ.c)>=0&&wgMembers(WZ.c).length>1}
function wgSame(a,b){return !!(a&&b&&a.wg&&b.wg&&a.wg.g===b.wg.g)}
function wgName(q){const t=S.tracks[wzTrackOf(q)];return (t&&t.name)||q.name||'Clip'}
/* the source second of a clip that plays at song beat X with no warp (how it sits in the recording) */
function wgSrcAt(q,X){return wrpInv(warpDefault(q),X-(q.start-q.off))}
function wgMute(f){WG.mute++;try{return f()}finally{WG.mute--}}
function wgWarpOn(q){if(q.warp&&q.warp.on)return;q.warp={mode:q.warp&&q.warp.mode,mp:q.warp&&q.warp.mp,on:true,pts:(q.warp&&q.warp.pts)||warpDefault(q)};if(!q.warp.mode)delete q.warp.mode;if(!q.warp.mp)delete q.warp.mp;try{wrpAuto(q)}catch(e){}}
/* moving a clip is not a marker edit: its markers keep the group's song beats at the next edit (the clips stay locked in phase) */
function wgPtsKey(q){return q.warp&&q.warp.pts?q.warp.pts.map(p=>p.s.toFixed(5)+'/'+p.b.toFixed(5)).join(';'):''}
/* one clip's markers made from the leader's: same song beat, source seconds moved by the two clips' places in the recording */
function wgDerive(L,m){const PL=L.warp.pts,ogL=L.start-L.off,ogM=m.start-m.off,dur=m.dur||(m.warp.pts[m.warp.pts.length-1].s),sh=L.wg.o-m.wg.o;/* member second s = leader second (s+sh) */
  const toB=sL=>warpMap(PL,sL)+ogL-ogM,O=m.warp&&m.warp.pts||warpDefault(m),lo=PL[0].s-sh,hi=PL[PL.length-1].s-sh,out=[];
  /* parts of this clip's audio the leader does not reach keep their own markers */
  if(lo>1e-4){for(const p of O)if(p.s<lo-1e-4)out.push(Object.assign({},p))}else out.push({s:0,b:toB(sh)});
  for(let k=0;k<PL.length;k++){const p=PL[k],s=p.s-sh;if(s<=1e-4||s>=dur-1e-4)continue;const q={s,b:p.b+ogL-ogM};if(p.hit)q.hit=1;if(k===0||k===PL.length-1)q.e=1;out.push(q)}
  if(hi<dur-1e-4){for(const p of O)if(p.s>hi+1e-4)out.push(Object.assign({},p))}else out.push({s:dur,b:toB(dur+sh)});
  out.sort((a,b)=>a.s-b.s);const P=[];for(const p of out){if(P.length&&p.s-P[P.length-1].s<1e-4)continue;if(P.length&&p.b<=P[P.length-1].b+.001)p.b=P[P.length-1].b+.001;P.push(p)}
  if(P.length<2)return null;P[0].s=0;P[P.length-1].s=dur;
  /* the leader's own ends are only needed where the line bends there */for(let k=P.length-2;k>0;k--){if(!P[k].e)continue;const a=P[k-1],z=P[k+1];if(Math.abs(a.b+(z.b-a.b)*(P[k].s-a.s)/Math.max(1e-9,z.s-a.s)-P[k].b)<1e-5)P.splice(k,1);else delete P[k].e}return P}
function wgSyncFrom(L){if(!L||!L.wg||!L.warp||!L.warp.pts)return 0;let n=0;for(const m of wgMembers(L)){if(m===L)continue;if(!m.warp){if(!L.warp.on)continue;wgWarpOn(m)}const P=wgDerive(L,m);if(!P)continue;
    const k=P.map(p=>p.s.toFixed(5)+'/'+p.b.toFixed(5)).join(';');if(k!==m.warp.pts.map(p=>p.s.toFixed(5)+'/'+p.b.toFixed(5)).join(';')){m.warp.pts=P;n++}}return n}
/* every edit goes through changed(): the clip of a group that moved leads, the others follow (the open clip leads when it moved) */
function wgSync(){if(UI.wgX===false||!S||!S.tracks)return;const G=new Map();for(const t of S.tracks)for(const q of t.clips)if(q.wg&&wgAudio(q)){let a=G.get(q.wg.g);if(!a)G.set(q.wg.g,a=[]);a.push(q)}
  if(!G.size){if(WG.last.size)WG.last.clear();return}
  if(!WG.mute)for(const[g,M]of G){if(M.length<2)continue;const ch=M.filter(q=>WG.last.get(q.id)!==wgPtsKey(q));if(!ch.length)continue;const L=WZ.on&&WZ.c&&ch.includes(WZ.c)?WZ.c:WZ.on&&WZ.c&&M.includes(WZ.c)&&ch.every(q=>!WG.last.has(q.id))?WZ.c:ch[0];if(L.warp&&L.warp.pts)wgSyncFrom(L)}
  WG.last.clear();for(const M of G.values())for(const q of M)WG.last.set(q.id,wgPtsKey(q))}
{const _ch=changed;changed=function(){try{wgSync()}catch(e){console.error('task WG',e)}return _ch.apply(this,arguments)}}
/* the tracks of the group (the open one is made tall by task WZ; the others grow a little so their markers can be seen) */
function wgRefresh(c){c=c||WZ.c;WG.tr=null;WG.hk='';if(!c||!c.wg||!wgOk())return;const M=wgMembers(c);if(M.length<2)return;WG.tr=new Set(M.map(q=>S.tracks[wzTrackOf(q)]).filter(Boolean))}
{const _lz=lgzTh;lgzTh=function(x){const b=_lz.apply(this,arguments);if(!WG.tr||!WZ.on||UI.wzTall===false)return b;const t=typeof x==='number'?S.tracks[x]:x;if(!t||t===WZ.t||!WG.tr.has(t))return b;return Math.max(b,Math.round(Math.min(Math.max(V.th*1.5,150),260)))}}
/* the magnifier and the loop cover all the clips of the group */
function wgSpan(c){const M=wgMembers(c);if(M.length<2)return null;let a=1e9,z=-1e9;for(const q of M){if(wzTrackOf(q)<0)continue;a=Math.min(a,q.start);z=Math.max(z,q.start+q.len)}return z>a?{start:a,len:z-a,off:0}:null}
{const _g=wzGeom;wzGeom=function(){const c=WZ.c,u=c&&wgOk()&&wgSpan(c);if(!u)return _g.apply(this,arguments);WZ.c=u;try{return _g.apply(this,arguments)}finally{WZ.c=c}}}
{const _l=wzLoop;wzLoop=function(c){const u=c&&wgOk()&&wgSpan(c);return _l.call(this,u||c)}}
/* drafts: parking, opening again and Apply take the whole group */
{const _p=wzPark;wzPark=function(c){return wgMute(()=>{let n=0;if(c&&c.wg&&UI.wgX!==false)for(const m of wgMembers(c))if(m!==c)n+=_p(m);return n+_p(c)})}}
{const _b=wzBegin;wzBegin=function(c){return wgMute(()=>{const r=_b(c);if(c&&c.wg&&UI.wgX!==false)for(const m of wgMembers(c))if(m!==c)_b(m);return r})}}
{const _a=wzApply;wzApply=function(){const c=WZ.c;return wgMute(()=>{if(c&&c.wg&&UI.wgX!==false)for(const m of wgMembers(c))if(m!==c&&WZ.org.get(m.id)!==wzSig(m.warp))WZ.dft.set(m.id,wzSig(m.warp));return _a.apply(this,arguments)})}}
/* opening: several picked audio clips become a group; another clip of the open group becomes the one being edited without closing anything */
function wgPicked(c){const ids=new Set(SELCS);if(selC!=null)ids.add(selC);if(!ids.has(c.id)||ids.size<2)return[];const out=[];for(const t of S.tracks)for(const q of t.clips)if(ids.has(q.id)&&wgAudio(q))out.push(q);return out.length>1?out:[]}
function wgLink(c,L){/* c = the open clip; L = clips to join its group */const add=L.filter(q=>q!==c&&!wgSame(q,c));if(!add.length)return 0;pushUndo();
  if(!c.wg)c.wg={g:'g'+Date.now().toString(36)+Math.floor(Math.random()*1296).toString(36),o:0};
  for(const q of add){const a=Math.max(q.start,c.start),z=Math.min(q.start+q.len,c.start+c.len),X=z>a?(a+z)/2:q.start;/* o: source seconds against the group (same recording = same place when unwarped) */
    const o=wgSrcAt(q,X)-wgSrcAt(c,X)+c.wg.o;wgMute(()=>wzBegin(q));q.wg={g:c.wg.g,o};try{wrpOns(q)}catch(e){}}
  return add.length}
function wgAfter(){wgRefresh();WZ.sk='';try{wzGeom();V.ppb=WZ.pm;V.x=WZ.vx;layoutRows();renderHeaders();wzLoop(WZ.c)}catch(e){}WG.last.clear();wgMute(()=>wgSyncFrom(WZ.c));changed(false);WZ.bk='';try{wzBarPaint()}catch(e){}UVT.force=1;dirty=true}
{const _e=wzEnter;wzEnter=function(c){if(!c||UI.wgX===false)return _e.apply(this,arguments);
  if(WZ.on&&WZ.c&&c!==WZ.c&&wgSame(c,WZ.c)&&wzTrackOf(WZ.c)>=0){/* switch inside the group */WZ.c=c;WZ.t=S.tracks[wzTrackOf(c)]||null;selC=c.id;WZ.sel.clear();WZ.hsel.clear();WZ.sgK='';WZ.oc=null;wzHpClose();wgRefresh();try{wzTall(c)}catch(e){}WZ.bk='';try{wzBarPaint()}catch(e){}UVT.force=1;dirty=true;return true}
  const pk=!WZ.on&&wgOk()?wgPicked(c):[];/* linked before opening, so the magnifier and the loop open on all of them */const n=pk.length?wgLink(c,pk):0;wgRefresh(c);const r=wgMute(()=>_e.apply(this,arguments));if(!r||!WZ.on||WZ.c!==c)return r;
  if(c.wg){for(const m of wgMembers(c)){wgMute(()=>wgWarpOn(m));try{wrpOns(m)}catch(e){}}wgAfter();if(n)toast(wgMembers(c).length+' clips linked: they share one set of markers and stay in phase until you press Unlink. ⌘-click a clip adds or takes it out.')}else wgRefresh();return r}}
{const _lv=wzLeave;wzLeave=function(){const r=_lv.apply(this,arguments);WG.tr=null;return r}}
{const _rs=restore;restore=function(){const r=_rs.apply(this,arguments);if(WZ.on){wgRefresh();if(WG.tr)try{layoutRows();renderHeaders()}catch(e){}}return r}}
/* ⌘/Ctrl-click: add a clip to the open group, or take it out */
function wgDrop(q){const c=WZ.c;if(!q||!q.wg)return;pushUndo();delete q.wg;wgMute(()=>{const o=WZ.org.get(q.id);if(o!=null){const w=JSON.parse(o);if(w)q.warp=w;else delete q.warp;WZ.org.delete(q.id)}WZ.dft.delete(q.id)});
  if(c&&c.wg&&wgMembers(c).length<2){delete c.wg}wgAfter();toast('Taken out of the linked warp: it plays as before.')}
function wgToggle(q){const c=WZ.c;if(!c||!q||q===c||!wgAudio(q))return;if(wgSame(q,c)){wgDrop(q);return}const n=wgLink(c,[q]);if(n){wgAfter();toast('Linked: '+wgMembers(c).length+' clips share these markers.')}}
addEventListener('pointerdown',e=>{if(!WZ.on||!WZ.oc||!(e.metaKey||e.ctrlKey)||!wgOk())return;const q=WZ.oc.c;WZ.oc=null;e.preventDefault();e.stopImmediatePropagation();wgToggle(q)},true);
{const _sd=wzSide;wzSide=function(e,x,y){if(!(e&&(e.metaKey||e.ctrlKey))||!wgOk())return _sd.apply(this,arguments);const s=x<WZ.xa?'L':'R',v=WZ[s],sv={x:V.x,ppb:V.ppb};let H=null;V.x=v.x;V.ppb=v.ppb;WZ.inSide=1;try{H=arrHit(x,y)}finally{V.x=sv.x;V.ppb=sv.ppb;WZ.inSide=0}
  if(H&&H.c&&wgAudio(H.c))wgToggle(H.c);dirty=true}}
/* Unlink: every clip keeps its warp; the other clips' unapplied edits wait as drafts (Apply takes them, as for any other clip) */
function wgUnlink(){const c=WZ.c;if(!c||!c.wg)return;const M=wgMembers(c);pushUndo();for(const q of M)delete q.wg;wgMute(()=>{for(const q of M)if(q!==c)wzPark(q)});wgAfter();toast('Unlinked: '+M.length+' clips are warped on their own again.')}
/* the star: only that clip's hits count for the bottom rail, Find hits and Quantize */
function wgStar(q){const c=WZ.c;if(!q||!q.wg)return;const on=!q.wg.r;for(const m of wgMembers(q))delete m.wg.r;if(on)q.wg.r=1;WG.hk='';WZ.sgK='';try{wzHpCount()}catch(e){}changed(false);dirty=true}
function wgRef(c){return wgMembers(c).find(q=>q.wg.r)||null}
/* the hits of the group (or of the starred clip), as source seconds of the open clip */
function wgHits(c){const M=wgMembers(c),ref=M.find(q=>q.wg.r),src=ref?[ref]:M,k=wzSens(c);
  const key=src.map(q=>q.id+':'+q.wg.o+':'+(Array.isArray(WRPON.get(q.buf))?WRPON.get(q.buf).length:'p')).join(',')+'|'+k+'|'+c.id;if(WG.hk===key)return WG.hv;
  let out=[],wait=false;for(const q of src){const O=WRPON.get(q.buf);if(!Array.isArray(O)){wait=true;try{wrpOns(q)}catch(e){}continue}const v=wzScores(q),n=Math.max(0,Math.round(O.length*k));
    const ord=v?[...v.keys()].sort((a,b)=>v[b]-v[a]).slice(0,n):O.map((_,i)=>i);for(const i of ord)out.push(O[i]+q.wg.o-c.wg.o)}
  if(!out.length&&wait)return null;out.sort((a,b)=>a-b);const D=[];for(const s of out)if(!D.length||s-D[D.length-1]>.006)D.push(s);if(!wait){WG.hk=key;WG.hv=D}return D}
{const _s=wzSug;wzSug=function(c){if(c&&c===WZ.c&&wgOn())return wgHits(c);return _s.apply(this,arguments)}}
/* Quantize with no hit markers yet: markers first on the group's hits (or the starred clip's), then the usual quantize */
{const _q=warpQuantize;warpQuantize=function(c,grid,str){if(c&&c===WZ.c&&wgOn()&&c.warp&&c.warp.on&&!c.warp.pts.some(q=>q.hit)){const L=wgHits(c);if(L&&L.length)wzAddHits(c,L)}return _q.apply(this,arguments)}}
/* A/B in the bar switches the whole group */
{const _ba=wzBarAct;wzBarAct=function(id,el){const c=WZ.c;if(id==='wg'&&c){wgMenu(c);return}const r=_ba.apply(this,arguments);if(id==='ab'&&c&&wgOn()){const on=!!(c.warp&&c.warp.on);for(const m of wgMembers(c))if(m!==c&&m.warp)m.warp.on=on;changed(false);dirty=true}return r}}
function wgMenu(c){const M=wgMembers(c);openMenu(WZ.bx||200,(WZ.by||200)+34,[{head:'Linked: one set of markers, kept in phase'},...M.map(q=>({label:(q.wg.r?'★ ':'')+wgName(q)+(q===c?' (open)':''),check:!!q.wg.r,sub:q.wg.r?'the reference: only its hits count. Click for all clips again':'make it the reference for Find hits and Quantize',act:()=>wgStar(q)})),
  '-',{label:'Unlink',sub:'each clip keeps its warp and is edited on its own again',act:wgUnlink},{head:'⌘-click another clip to add it or take it out'}])}
{const _bp=wzBarPaint;wzBarPaint=function(){const r=_bp.apply(this,arguments);const b=WZ.bar,c=WZ.c;if(!b||!c)return r;let el=b.querySelector('[data-wz="wg"]');const on=wgOn();
  if(!on){if(el)el.remove();return r}const M=wgMembers(c),ref=M.find(q=>q.wg.r),t='Linked: '+M.length+(ref?' · ★ '+wgName(ref):'')+' ▾';
  if(!el){el=document.createElement('button');el.type='button';el.dataset.wz='wg';el.className='on';el.title='Clips warped together: star a reference, or Unlink';const row=b.querySelector('.wqr')||b,ap=row.querySelector('[data-wz="apply"]');row.insertBefore(el,ap||null)}
  if(el.textContent!==t)el.textContent=t;const ap=b.querySelector('[data-wz="apply"]');if(ap){const n=M.length+[...WZ.dft.keys()].filter(id=>!M.some(q=>q.id===id)).length,at='Apply ('+n+' clips)'+(b.classList.contains('wq')?'':' ✓');if(ap.textContent!==at)ap.textContent=at}return r}}
/* drawing: the shared markers on the other clips of the group, a chain mark and the star */
function wgDeco(g){const c=WZ.c;if(!wgOn()||!c.warp||!c.warp.pts)return;const P=c.warp.pts,ogL=c.start-c.off,M=wgMembers(c);g.save();g.font='600 10px Inter, Arial, sans-serif';
  for(const m of M){const i=wzTrackOf(m);if(i<0)continue;const G=clipGeom(i,m);if(G.y>arr.height||G.y+G.h<AY||G.h<8)continue;const x0=Math.max(G.x,WZ.xa),x1=Math.min(G.x+G.w,WZ.xb);if(x1<=x0)continue;
    g.save();g.beginPath();g.rect(x0,Math.max(G.y,AY),x1-x0,G.h);g.clip();if(m!==c){g.fillStyle='rgba(255,255,255,.28)';for(let k=1;k<P.length-1;k++){const b=ogL+P[k].b;if(b<m.start||b>m.start+m.len)continue;g.fillRect(Math.round(X0+(b-V.x)*V.ppb),G.by,1,G.y+G.h-G.by)}}
    const tx=(m.wg.r?'★ ':'')+'linked';g.fillStyle='rgba(8,10,18,.6)';const tw=g.measureText(tx).width+10;rr(g,x1-tw-4,G.by+3,tw,14,7);g.fill();g.fillStyle=m.wg.r?'#ffe39a':'rgba(220,226,238,.85)';g.fillText(tx,x1-tw+1,G.by+13);g.restore()}g.restore()}
{const _dd=wzDeco;wzDeco=function(g){const r=_dd.apply(this,arguments);try{wgDeco(g)}catch(e){console.error('task WG',e)}return r}}
/* the warp view's test hooks were taken before these wrappers: point them at the wrapped functions */
if(window.WZ_HOOKS)Object.assign(window.WZ_HOOKS,{enter:wzEnter,leave:wzLeave,apply:wzApply,sug:c=>wzSug(c||WZ.c)});
window.WG_HOOKS={link:(c,L)=>{const n=wgLink(c,L);if(n&&WZ.on)wgAfter();return n},unlink:wgUnlink,toggle:wgToggle,star:wgStar,members:c=>wgMembers(c||WZ.c),hits:c=>wgHits(c||WZ.c),on:wgOn,derive:wgDerive};
/* ===== end task WG ===== */
