/* ===== task VE2 (Ilja, 14 Dec 2026: "one consolidated engine"; the value engine, docs/perf/value-engine-design.md section 4 row VE2, notes in docs/perf/value-engine-ve2.md) =====
   One paint pass for control values. Wrappers only; no loop, timer, canvas, layer or box read of its own.
   BEFORE    five painters each searched the whole page for controls (document.querySelectorAll('[data-c]'): about 11 000 elements with a big song
             and the devices open) and compared every control's value with what it shows: mglPaintAuto (automation playing, task MGL/CUL 4), pcaPaint
             (modulators, clip envelopes, PW 4b slow branch, task PCA), culKnobRow (a header row coming into view, CUL 4), pwauPaint (421Thalamus
             playing the lanes, PW 4b) and ctlPaintId (every Push knob tick and learned MIDI move).
   NOW       (ON by default; UI.vePaint=false = the old searches, an emergency fallback) one element index keeps every control element: by control id (data-c), by parameter id (pid, the
             PAREG id of the value engine, through VE1's vePid) and the pinned-window copies (pn:). It is kept up to date by one MutationObserver
             (added subtrees, data-c changes; removed elements are dropped at the next pass), so no painter searches the page any more. The five
             painters call vePaint(root, kind): the same compare as before (value differs from what the control last showed, el._mglV of task MGL)
             over the indexed elements, with the same skips (rows scrolled out of view under CUL 4) and the same counters (MGL, PCA, PWAU, VE0).
   NO DIRTY WALK (yet) a pass that looked only at the parameters set since the last one was built and measured, and its cross-check caught a
             fader it would have left stale (a group's level writes its member tracks' volumes directly, with no set event). Until every writer goes
             through the registry (VE5, VE9), the pass compares every indexed control (0.06 ms at Heavy, was 0.25 ms with the search). The
             engine-reported values of VE8 come in through VE_HOOKS.paintPid, which touches only that parameter's controls.
   CHECKS    UI.veX=false: no cross-check. Otherwise once a second (only while painters run): the index against one real page search
             (VE_HOOKS.cross('ve2.index'); a difference is counted in veStat().ve2.xbad and the index is rebuilt from that search on the spot).
   API       VE_HOOKS.els(cid) = the indexed elements of a control id; VE_HOOKS.elsP(pid) = of a parameter; VE_HOOKS.paint(root?) = one pass;
             VE_HOOKS.paintPid(pid) = repaint that parameter's controls (VE4/VE6/VE8/VE10 use these; VE10 adds the ring in a paintCtl wrapper).
   Not covered: paintSel and paintAll are const arrows in the main block (cannot be wrapped); they search per event (a click), not per frame. */
const VE2={mo:null,all:new Set(),byC:new Map(),pn:new Set(),g:0,rmp:0,sc:new WeakMap(),byP:null,loose:null,pk:'',xT:0,
  n:{pass:0,seen:0,painted:0,build:0,sub:0,add:0,rm:0,attr:0,mut:0,qsa:0,scope:0,byp:0,x:0,xbad:0,id:0,tgv:0,err:0}};
function veIxOn(){try{return UI.vePaint!==false&&typeof CT!=='undefined'}catch(e){return false}}
function veIxAdd(el){const c=el.getAttribute('data-c');if(c==null){veIxDel(el);return}if(el._veC===c&&VE2.all.has(el))return;if(el._veC!==undefined)veIxDel(el);
  el._veC=c;VE2.all.add(el);let s=VE2.byC.get(c);if(!s)VE2.byC.set(c,s=new Set());s.add(el);if(c.startsWith('pn:'))VE2.pn.add(el);VE2.g++;VE2.n.add++}
function veIxDel(el){if(!VE2.all.delete(el))return;const c=el._veC,s=VE2.byC.get(c);if(s){s.delete(el);if(!s.size)VE2.byC.delete(c)}VE2.pn.delete(el);el._veC=undefined;VE2.g++;VE2.n.rm++}
function veIxMut(L){const N=VE2.n;N.mut+=L.length;
  for(let k=0;k<L.length;k++){const m=L[k];if(m.type==='attributes'){N.attr++;if(m.target.nodeType===1)veIxAdd(m.target);continue}
    if(m.removedNodes.length&&!VE2.rmp){const R=m.removedNodes;for(let i=0;i<R.length;i++)if(R[i].nodeType===1){VE2.rmp=1;break}}
    const A=m.addedNodes;for(let i=0;i<A.length;i++){const n=A[i];if(n.nodeType!==1)continue;if(n.hasAttribute('data-c'))veIxAdd(n);
      if(n.firstElementChild){N.sub++;N.qsa++;const q=n.querySelectorAll('[data-c]');for(let j=0;j<q.length;j++)veIxAdd(q[j])}}}}
function veIxStart(){const N=VE2.n;VE2.all.clear();VE2.byC.clear();VE2.pn.clear();VE2.byP=null;VE2.g++;N.build++;N.qsa++;
  for(const el of document.querySelectorAll('[data-c]')){el._veC=undefined;veIxAdd(el)}
  VE2.mo=new MutationObserver(veIxMut);VE2.mo.observe(document.documentElement,{childList:true,subtree:true,attributes:true,attributeFilter:['data-c']})}
function veIxStop(){if(VE2.mo){VE2.mo.disconnect();VE2.mo=null}VE2.all.clear();VE2.byC.clear();VE2.pn.clear();VE2.byP=null;VE2.sc=new WeakMap()}
/* before every pass: switch state, the observer's pending records (a render just before a paint in the same task), removed elements */
function veIxPrep(){if(!veIxOn()){if(VE2.mo)veIxStop();return false}if(!VE2.mo)veIxStart();else{const L=VE2.mo.takeRecords();if(L.length)veIxMut(L)}
  if(VE2.rmp){VE2.rmp=0;for(const el of VE2.all)if(!el.isConnected)veIxDel(el)}return true}
/* the indexed elements under root (document = all of them), cached per root until the index changes */
function veIxList(root){if(!root||root===document||root===document.documentElement||root===document.body)return VE2.all;
  const c=VE2.sc.get(root);if(c&&c.g===VE2.g)return c.a;const a=[];if(root.isConnected)for(const el of VE2.all)if(root.contains(el))a.push(el);VE2.n.scope++;VE2.sc.set(root,{g:VE2.g,a});return a}
/* parameter id -> elements, rebuilt when the index, the registry (VE.gen) or the selected track (fx: ids follow it) changed */
function veIxByP(){let G=0;try{G=VE.gen}catch(e){}let st='';try{st=String(selT)}catch(e){}const k=VE2.g+'|'+G+'|'+st;if(VE2.byP&&VE2.pk===k)return VE2.byP;
  const P=new Map(),loose=[];VE2.n.byp++;
  for(const el of VE2.all){const C=CT.get(el._veC);if(!C){loose.push(el);continue}let pid=C._vp;if(pid===undefined){try{pid=C._vp=vePid(el._veC)}catch(e){pid=null}}
    if(!pid){loose.push(el);continue}let s=P.get(pid);if(!s)P.set(pid,s=[]);s.push(el)}
  VE2.byP=P;VE2.loose=loose;VE2.pk=k;return P}
/* paint one element if its value differs from what it shows; true = painted */
function vePaintEl(el){const C=CT.get(el._veC);if(!C)return false;let v;try{v=C.get()}catch(e){return false}if(v===el._mglV)return false;paintCtl(el);return true}
function veCulled(el){let h=el._culH;if(h===undefined)h=el._culH=el.closest('#hdrin .hdr')||null;return!!h&&CUL.v.get(h)===false}
/* the pass. kind: 'mgl' (whole page, automation), 'pca' (root, modulators / envelopes), 'cul' (one header row), 'pwau', 'api'. Returns [seen, painted]. */
function vePaint(root,kind){const N=VE2.n;N.pass++;let seen=0,pt=0;const cul=kind==='mgl'&&!(UI.culPa===false||UI.culX===false),now=performance.now();
  for(const el of veIxList(root)){seen++;if(cul&&veCulled(el))continue;if(vePaintEl(el))pt++}
  if(UI.veX!==false&&now-VE2.xT>1000){VE2.xT=now;veIxCheck()}N.seen+=seen;N.painted+=pt;return[seen,pt]}
/* cross-check: the index holds exactly the page's control elements (one real search, at most once a second while painters run) */
function veIxCheck(){const N=VE2.n;N.x++;N.qsa++;const q=document.querySelectorAll('[data-c]');let ok=q.length===VE2.all.size;if(ok)for(let i=0;i<q.length;i++)if(!VE2.all.has(q[i])||q[i]._veC!==q[i].getAttribute('data-c')){ok=false;break}
  if(!ok){N.xbad++;for(const el of[...VE2.all])veIxDel(el);for(let i=0;i<q.length;i++)veIxAdd(q[i])}try{VE_HOOKS.cross('ve2.index',ok,ok?undefined:q.length+'/'+VE2.all.size)}catch(e){}}
function veCount(k){try{VE_HOOKS.count(k)}catch(e){}}
/* the five painters */
{const _a=mglPaintAuto;mglPaintAuto=function(){let off=false;try{off=UI.mglPa===false}catch(e){}if(off||!veIxPrep())return _a.apply(this,arguments);
  veCount('mglPaintAuto');try{const r=vePaint(null,'mgl');MGLP.all+=r[0];MGLP.n+=r[1]}catch(e){VE2.n.err++;console.error('task VE2',e);return _a.apply(this,arguments)}}}
{const _p=pcaPaint;pcaPaint=function(root){let off=false;try{off=UI.pcaPaint===false}catch(e){}if(off||!veIxPrep())return _p.apply(this,arguments);
  veCount('pcaPaint');try{const r=vePaint(root||document,'pca');PCA.seen+=r[0];PCA.n+=r[1]}catch(e){VE2.n.err++;console.error('task VE2',e);return _p.apply(this,arguments)}}}
{const _c=culKnobRow;culKnobRow=function(h){if(!h||!veIxPrep())return _c.apply(this,arguments);try{vePaint(h,'cul')}catch(e){VE2.n.err++;return _c.apply(this,arguments)}}}
{const _w=pwauPaint;pwauPaint=function(){if(!veIxPrep())return _w.apply(this,arguments);try{const r=vePaint(null,'pwau');PWAU.paints+=r[1];PWAU.skipped+=r[0]-r[1]}catch(e){VE2.n.err++;return _w.apply(this,arguments)}}}
{const _p=ctlPaintId;ctlPaintId=function(id,from){if(typeof id!=='string'||!veIxPrep())return _p.apply(this,arguments);VE2.n.id++;
  CTL.mv=from||null;try{const s=VE2.byC.get(id);if(s)for(const el of[...s])if(el.isConnected)paintCtl(el);
    if(VE2.pn.size){const suf=':'+id;for(const el of[...VE2.pn])if(el.isConnected&&el._veC.endsWith(suf))paintCtl(el)}}finally{CTL.mv=null}
  if(from){const ms=ctlIndex().byT.get(id);if(ms)for(const m of ms)if(m!==from)ctlFbQ(m);const r=CTL.rt.get(from);if(r&&from.fb!==false)CTL.sent.set(from.id,ctlOutVal(from))}}}
/* group volume (task TGV): a group's level moves its member tracks; their faders were repainted with paintSel (one page search per fader,
   two per member track, every frame while a group's volume is automated). The same queue and frame, painted from the index. */
function vePaintC(cid){const s=VE2.byC.get(cid);if(!s)return 0;let n=0;for(const el of[...s])if(el.isConnected){paintCtl(el);n++}return n}
{const _t=tgVolPaint;tgVolPaint=function(g){if(!veIxOn())return _t.apply(this,arguments);for(const m of grpMembers(g,true))TGVQ.add(m.id);if(TGVP)return;
  TGVP=requestAnimationFrame(()=>{TGVP=0;const ids=[...TGVQ];TGVQ.clear();if(!veIxPrep()){for(const id of ids){try{paintSel('hd:'+id);paintSel('mx:'+id+':vol')}catch(e){}}if(ids.includes(selT))try{paintSel('fx:vol')}catch(e){}dirty=true;return}
    VE2.n.tgv++;for(const id of ids){try{vePaintC('hd:'+id);vePaintC('mx:'+id+':vol')}catch(e){}}if(ids.includes(selT))try{vePaintC('fx:vol')}catch(e){}dirty=true})}}
/* hooks */
{const H=window.VE_HOOKS=window.VE_HOOKS||{};H.stat=H.stat||[];H.resets=H.resets||[];
  H.els=cid=>veIxPrep()?[...(VE2.byC.get(cid)||[])]:[...document.querySelectorAll(`[data-c="${CSS.escape(cid)}"]`)];
  H.elsP=pid=>{if(!veIxPrep())return[];return(veIxByP().get(pid)||[]).slice()};
  H.paint=root=>veIxPrep()?vePaint(root||null,'api'):(pcaPaint(root||document),null);
  H.paintPid=pid=>{if(!veIxPrep())return 0;let n=0;for(const el of veIxByP().get(pid)||[])if(el.isConnected&&vePaintEl(el))n++;return n};
  H.stat.push(()=>({ve2:Object.assign({on:!!VE2.mo,els:VE2.all.size,ids:VE2.byC.size,pins:VE2.pn.size},VE2.n)}));
  H.resets.push(()=>{for(const k in VE2.n)VE2.n[k]=0})}
/* ===== end of task VE2 ===== */
