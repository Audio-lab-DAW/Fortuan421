/* ===== task ASM20 (13 Dec 2026, Ilja): only the range you are on keeps the edit; every clip's unsaved work is kept short-term =====
   (1) Changing the range (Whole lane -> Clip, Selection, bars from playhead ...) puts everything OUTSIDE the new range back to how it was
       when the editor opened; the controls stay, so the edit is re-made on the new range only. Editor Undo brings the old range back.
   (2) Picking another clip while the editor is open (click it on the arrangement, or its envelope pencil) moves the editor to that clip.
       The previous clip's pending work (dots + every control + its own undo list) goes into a small stash and that clip goes back to how it was.
       Picking the clip again brings the work back exactly; a small "Back to ..." button in the footer does the same.
   Cost: nothing per frame (one string compare in the existing box tick); copies are made only when the clip or range changes. Stash max 8 clips. */
const ASM20_MAX=8;
function asm20Sig(W){const r=asmRange();const ctx=r.k==='clip'?String(r.id||''):'';const part=r.k==='bars'?'bars|'+W.nb+'|'+(typeof pos!=='undefined'?pos:0):r.k+'|'+(+r.a).toFixed(5)+'|'+(+r.b).toFixed(5);return{ctx,key:ctx+'#'+part,r}}
const asm20Same=(a,b)=>JSON.stringify(a||[])===JSON.stringify(b||[]);
function asm20Clip(id){for(const t of S.tracks)for(const c of t.clips||[])if(c.id===id)return{t,c};return null}
/* everything back to how it was when the editor opened (the undo entry and W.dirty stay) */
function asm20PutOrig(W){if(W.ec){for(const tt of S.tracks)for(const cc of tt.clips)if(W.oe.has(cc.id)){const o=W.oe.get(cc.id);if(asm20Same(cc.env&&cc.env[W.ek],o))continue;cc.env=cc.env||{};cc.env[W.ek]=o?asmCl(o):[]}dirty=true;changed(false)}
  else{const L=S.pauto[W.id]||(S.pauto[W.id]=[]);if(!asm20Same(L,W.orig))L.splice(0,L.length,...(W.orig?asmCl(W.orig):[]));asmTouch(W.id)}}
/* a parameter lane: the original outside [a,b], the current lane inside (a jump at an edge only where the two differ) */
function asm20Merge(O,L,a,b,def){const e=1e-6,out=q=>q.b<a-e||q.b>b+e;O=O||[];if(asm20Same(L.filter(out),O.filter(out)))return null;
  const o=asmCl(O),l=asmCl(L);asmCutArr(o,a,b,def);asmCutArr(l,a,b,def);const ins=l.filter(q=>!out(q));
  if(asm20Same(ins,o.filter(q=>!out(q))))return asmCl(O);
  const oa=o.find(q=>Math.abs(q.b-a)<e),ob=o.find(q=>Math.abs(q.b-b)<e),R=o.filter(q=>q.b<a-e);
  if(oa&&ins.length&&Math.abs(oa.v-ins[0].v)>1e-6){const x={b:oa.b,v:oa.v};R.push(x)}
  R.push(...ins);if(ins.length&&ob&&Math.abs(ob.v-ins[ins.length-1].v)>1e-6){delete R[R.length-1].c;R.push({b:ob.b,v:ob.v,...(ob.c?{c:ob.c}:{})})}else if(ob&&!ins.length)R.push({...ob});
  R.push(...o.filter(q=>q.b>b+e));return R}
/* (1) the range changed, same clip */
function asm20Range(W,r){const e=1e-6,pipe=W.bk==='pipe'&&W.base;
  if(W.ec){const cs=asmCS(W,r),keep=new Set(cs.map(c=>c.id));if(W.rep!==false)for(const c of cs)for(const x of asmGrp(W,c))keep.add(x.c.id);
    if(pipe){W.bm=W.bm||new Map();const B=[];for(const c of cs){if(!W.bm.has(c.id))W.bm.set(c.id,asmCl((c.env&&c.env[W.ek])||[]));for(const q of W.bm.get(c.id))B.push({...q,b:q.b+c.start})}W.base=B}
    let ch=false;for(const tt of S.tracks)for(const cc of tt.clips)if(W.oe.has(cc.id)&&!keep.has(cc.id)){const o=W.oe.get(cc.id);if(asm20Same(cc.env&&cc.env[W.ek],o))continue;cc.env=cc.env||{};cc.env[W.ek]=o?asmCl(o):[];ch=true}
    if(ch){dirty=true;changed(false)}}
  else{const L=S.pauto[W.id]||(S.pauto[W.id]=[]),def=asmDef(W),m=asm20Merge(W.orig,L,r.a,r.b,def);if(m){L.splice(0,L.length,...m);asmTouch(W.id)}
    if(pipe){const mb=asm20Merge(W.orig,W.base,r.a,r.b,def);if(mb)W.base=mb}}
  W.ov=(W.ov||[]).filter(o=>o.tb>=r.a-e&&o.tb<=r.b+e);W.lastCur=null;W.lastR=null;
  if(pipe)asmLive('pipe',asmPipeOn)}
const ASM20_CTL=['tl','t0','o','ga','simp','ov','base','bm','bk','gprev','gundo','lastCur','lastR','lastKeys','seed','rk','nb','cuL','cuC','cu','fit','hs','hi'];
/* (2) another clip: stash this clip's work, put everything back, bring the new clip's stash back (or start fresh) */
function asm20Switch(W,from,to){W.st=W.st||new Map();
  if(from&&W.dirty){const sn=asmSnap(W);let d=sn.d;if(W.ec)d=d.filter(([id,p])=>!asm20Same(p,W.oe.get(id)));else if(asm20Same(d,W.orig))d=null;
    if(d&&(!W.ec||d.length)){const ctl={};for(const k of ASM20_CTL)ctl[k]=W[k];W.st.delete(from);W.st.set(from,{d,ctl,at:Date.now()});while(W.st.size>ASM20_MAX)W.st.delete(W.st.keys().next().value)}else W.st.delete(from)}
  const sv=to?W.st.get(to):null;if(W.dirty||sv)asm20PutOrig(W);
  if(sv){W.st.delete(to);asmRestore(W,{d:sv.d});for(const k of ASM20_CTL)W[k]=sv.ctl[k];if(!W.hs||!W.hs.length){W.hs=[asmSnap(W)];W.hi=0}try{toast('Your edits on this clip are back.')}catch(e){}}
  else{asmFree();W.tl={scale:0,off:0,tilt:0,bend:0,phase:0,bendc:0,bendw:100,warp:0};W.t0={...W.tl};W.ga=false;W.ov=[];W.simp=false;W.gprev=null;W.gundo=false;W.bm=null;W.hs=[asmSnap(W)];W.hi=0}
  asmHBtn()}
function asm20Chk(W){if(!W||W.a20)return;const s=asm20Sig(W);if(W.sg==null){W.sg=s;return}if(s.key===W.sg.key)return;const o=W.sg;W.sg=s;W.a20=1;
  try{if(o.ctx&&s.ctx&&o.ctx!==s.ctx)asm20Switch(W,o.ctx,s.ctx);else if(W.dirty)asm20Range(W,s.r)}catch(e){console.error('task ASM20',e)}finally{W.a20=0}}
/* clicked another clip on the arrangement: an envelope editor follows it (same track) */
function asm20Sel(W){if(W.ec&&typeof selC!=='undefined'&&selC&&selC!==W.ec.id){const c=(W.t.clips||[]).find(q=>q.id===selC);if(c){W.ec=c;W.gn=1+asmGrp(W,c).length}}asmRender()}
function asm20Back(W,id){const f=asm20Clip(id);if(!f){W.st&&W.st.delete(id);asmRender();return}
  if(W.ec){if(f.t!==W.t)return;W.ec=f.c;W.gn=1+asmGrp(W,f.c).length}else W.rk='clip';selC=id;W.phk=pos+'|'+selC;dirty=true;asmRender()}
/* hooks into the editor */
/* the pipeline's base per clip (clip-local dots before any control ran), so a new range can be rebuilt from it */
{const _l=asmLive;asmLive=function(g,fn){const W=ASM.w;let cap=null;if(W&&W.ec&&!W.base){cap=new Map();for(const c of asmCS(W,asmRange()))cap.set(c.id,asmCl((c.env&&c.env[W.ek])||[]))}const r=_l.apply(this,arguments);if(cap&&W.base)W.bm=cap;return r}}
{const _r=asmRender;asmRender=function(){const W=ASM.w;if(W)asm20Chk(W);return _r.apply(this,arguments)}}
/* an empty envelope and no envelope are the same step (Restore writes [] for null, which used to end the redo list) */
{const _s=asmSnap;asmSnap=function(W){const s=_s.apply(this,arguments);if(W.ec){s.d=s.d.map(([id,p])=>[id,p&&p.length?p:null]);s.k=JSON.stringify(s.d)}s.rk=W.rk;return s}}
{const _s=asmRestore;asmRestore=function(W,sn){const r=_s.apply(this,arguments);if(sn&&sn.rk!==undefined&&ASM.w===W){W.rk=sn.rk;W.sg=asm20Sig(W)}return r}}
/* the envelope pencil of another clip on the same lane moves the open editor instead of closing it (so the work is stashed, not thrown away) */
{const _m=asmMake;asmMake=function(t,id,c,k,x,y){const W=ASM.w;if(W&&c&&W.ec&&!W.applied&&W.t===t&&W.ek===k){if(c!==W.ec){W.ec=c;W.gn=1+asmGrp(W,c).length;if(typeof selC!=='undefined'){selC=c.id;W.phk=pos+'|'+selC}asmRender()}const w=document.getElementById('asmWin');if(w){w.hidden=false;w.style.zIndex=++FWZ}return}
  const r=_m.apply(this,arguments);if(ASM.w){ASM.w.phk=(typeof pos!=='undefined'?pos:0)+'|'+(typeof selC!=='undefined'?selC:'');ASM.w.sg=asm20Sig(ASM.w)}return r}}
/* outside edits of the same envelope make the stash stale */
{const _t=tlEdSync;tlEdSync=function(k){const W=ASM.w;const r=_t.apply(this,arguments);if(W&&W.ec&&W.ek===k){W.st=null;W.sg=asm20Sig(W)}return r}}
/* the "Back to ..." button in the footer: the newest stashed clip that is not the one on screen */
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('#asmWin [data-a20]');if(!b||!ASM.w)return;e.stopPropagation();asm20Back(ASM.w,b.dataset.a20)},true);
{const _r=asmRender;asmRender=function(){const r=_r.apply(this,arguments);try{const W=ASM.w,w=document.getElementById('asmWin');if(!W||!w||!W.st||!W.st.size)return r;const cur=W.sg&&W.sg.ctx;let id=null;for(const k of W.st.keys())if(k!==cur)id=k;if(!id)return r;const f=asm20Clip(id);if(!f){W.st.delete(id);return r}
  const ft=w.querySelector('.asmft');if(ft)ft.insertAdjacentHTML('afterbegin',`<button class="asm20b" data-a20="${esc(id)}" title="You changed ${esc(f.c.name||'another clip')} before picking this clip. Click to go back to it with your edits.">&#x21a9; ${esc(f.c.name||'Clip')}</button>`)}catch(e){console.error('task ASM20 back',e)}return r}}
{const st=document.createElement('style');st.textContent='#asmWin .asm20b{max-width:110px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-size:10px;padding:2px 7px;border-radius:9px;border:1px solid color-mix(in srgb,var(--ec,#7cc4ff) 55%,transparent);background:color-mix(in srgb,var(--ec,#7cc4ff) 14%,transparent);color:inherit;margin-right:auto}';document.head.appendChild(st)}
/* ===== end of task ASM20 ===== */
