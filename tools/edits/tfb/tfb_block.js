/* ===== task TFB (Ilja, 16 Dec 2026, 04:25 Brussels): a track made taller than the others (audio clip edit, clip piano roll, warp,
   auto track zoom, capture...) shows the header controls for ITS OWN height: full-size buttons, the Normal layout and a level meter
   as tall as the row, while the other tracks keep the compact set. Before, #hdrin's size classes (big, huge, small, noaut, tiny, micro,
   nano, ufsm) came from V.th only, so the tall row kept the small set and a short meter.
   How: the header of a row taller than V.th already gets --th/--mh and .lgzbig from those modes. tfbSync (in the drawArr wrapper, one
   string compare per frame) gives such a header class tfbo plus its own size classes tfb-<size>, only when they differ from #hdrin's.
   Every CSS rule written for a size class on #hdrin is split once into (A) the same rule for all headers except a .tfbo one and (B) the
   same rule for a .tfbo header that has that size itself (:where keeps the specificity the same). Rules are rewritten lazily, the first
   time a tall row shows, and again only for style sheets added later. With the separate Compact layout (UI.hczCmp) the tall header is
   built with the Normal layout through the Per-track path (lfPtHdrs / lfPtHdrRun). No loop, timer, canvas or observer.
   Off: UI.tfb=false. Hooks: TFB_HOOKS.state() */
const TFB={k:null,els:[],ids:'',ss:new WeakSet(),sn:-1,rq:0,rules:0},TFB_SZ=['big','huge','small','noaut','tiny','micro','nano','ufsm'];
function tfbOn(){return!(typeof UI!=='undefined'&&UI&&UI.tfb===false)}
/* the size classes a header of height th gets (the same thresholds as drawArr and ufSmSync) */
function tfbCls(th){const o=[];if(th>=92)o.push('big');if(th>=150)o.push('huge');if(th<70)o.push('small');if(th<88)o.push('noaut');if(th<46)o.push('tiny');if(th<28)o.push('micro');if(th<21)o.push('nano');
  let zp=21;try{zp=UFSM.zp||ufSmZp()}catch(e){}try{if(ufSmOn(th,zp))o.push('ufsm')}catch(e){}return o}
/* selector rewriting: split a list / a complex selector at the top level */
function tfbSplit(s,ch){const o=[];let d=0,q=null,b=0;for(let i=0;i<s.length;i++){const c=s[i];if(q){if(c===q)q=null;continue}if(c==='"'||c==="'"){q=c;continue}if(c==='('||c==='[')d++;else if(c===')'||c===']')d--;else if(d===0&&ch(c,i)){o.push(s.slice(b,i));b=i+1}}o.push(s.slice(b));return o}
/* compounds and the combinators between them */
function tfbParts(cs){const P=[];let cur='',d=0,q=null;const flush=()=>{if(cur)P.push({c:cur});cur=''};
  for(let i=0;i<cs.length;i++){const c=cs[i];if(q){cur+=c;if(c===q)q=null;continue}if(c==='"'||c==="'"){q=c;cur+=c;continue}
    if(c==='('||c==='['){d++;cur+=c;continue}if(c===')'||c===']'){d--;cur+=c;continue}
    if(d===0&&(c===' '||c==='>'||c==='+'||c==='~'||c==='\n'||c==='\t')){flush();let j=i,cb='';while(j<cs.length&&/[\s>+~]/.test(cs[j])){if(!/\s/.test(cs[j]))cb=cs[j];j++}P.push({cb:cb||' '});i=j-1;continue}cur+=c}
  flush();return P}
function tfbJoin(P){return P.map(p=>p.c!=null?p.c:(p.cb===' '?' ':p.cb)).join('')}
/* add text to a compound, before a pseudo-element */
function tfbAdd(c,t){const i=c.indexOf('::');return i<0?c+t:c.slice(0,i)+t+c.slice(i)}
const TFB_RE=new RegExp('(:not\\(\\.('+TFB_SZ.join('|')+')\\))|\\.('+TFB_SZ.join('|')+')(?![\\w-])','g');
function tfbCx(cs){const P=tfbParts(cs.trim());const hi=P.findIndex(p=>p.c!=null&&/^#hdrin(?![\w-])/.test(p.c));if(hi<0)return null;
  const hc=P[hi].c,toks=[];const stripped=hc.replace(TFB_RE,(m,neg,nk,pk)=>{toks.push(neg?':not(.tfb-'+nk+')':'.tfb-'+pk);return''});if(!toks.length)return null;
  const si=P.length-1;if(si===hi||P[si].c==null)return null;
  /* A: every header but a tall one with its own sizes */
  const A=P.map(p=>Object.assign({},p));A[si].c=tfbAdd(A[si].c,':where(:not(.tfbo,.tfbo *))');
  /* B: the tall header, by its own size classes */
  let B=null;const hd=P.findIndex((p,i)=>i>hi&&p.c!=null&&/\.hdr(?![\w-])/.test(p.c));const Q=P.map(p=>Object.assign({},p));Q[hi].c=stripped||'#hdrin';
  if(hd>0){Q[hd].c=tfbAdd(Q[hd].c,':where(.tfbo)'+toks.join(''));B=tfbJoin(Q)}
  else if(P[hi+1]&&P[hi+1].cb===' '){Q.splice(hi+1,0,{cb:' '},{c:':where(.hdr.tfbo)'+toks.join('')});B=tfbJoin(Q)}
  return[tfbJoin(A),B]}
function tfbSel(sel){if(sel.indexOf('#hdrin')<0)return null;let ch=false;const o=[];
  for(const cs of tfbSplit(sel,c=>c===',')){let r=null;try{r=tfbCx(cs)}catch(e){r=null}if(r){ch=true;o.push(r[0]);if(r[1])o.push(r[1])}else o.push(cs)}return ch?o.join(','):null}
function tfbRules(L){for(const r of L){if(r.selectorText!=null){const n=tfbSel(r.selectorText);if(n){try{r.selectorText=n;TFB.rules++}catch(e){}}}else if(r.cssRules)try{tfbRules(r.cssRules)}catch(e){}}}
function tfbCss(){const SS=document.styleSheets;if(SS.length===TFB.sn)return;TFB.sn=SS.length;for(const sh of SS){if(TFB.ss.has(sh))continue;TFB.ss.add(sh);let L;try{L=sh.cssRules}catch(e){continue}if(L)tfbRules(L)}}
/* the tall headers that need a size of their own; with the Compact layout, rebuild the headers when that set changes */
function tfbIds(){if(!tfbOn()||typeof hdrin==='undefined'||!hdrin)return'';const H=tfbCls(V.th).join();let s='';
  for(let i=0;i<S.tracks.length;i++){let h;try{h=lgzTh(i)}catch(e){h=V.th}if(h>V.th&&tfbCls(h).join()!==H)s+=S.tracks[i].id+','}return s}
function tfbSync(){if(typeof hdrin==='undefined'||!hdrin)return;const on=tfbOn(),L=on?hdrin.getElementsByClassName('lgzbig'):[];
  let k=on?V.th+'|'+(UFSM.zp||0)+'|':'off';for(const e of L)k+=e.dataset.id+':'+e.style.getPropertyValue('--th')+';';
  if(k===TFB.k&&TFB.els.every(e=>e.isConnected))return;TFB.k=k;
  for(const e of TFB.els){e.classList.remove('tfbo');for(const z of TFB_SZ)e.classList.remove('tfb-'+z);tfbVm(e,0)}TFB.els=[];
  if(on&&L.length){const H=tfbCls(V.th).join();for(const e of[...L]){const h=parseFloat(e.style.getPropertyValue('--th'))||0;if(!h)continue;TFB.els.push(e);const c=tfbCls(h);
    if(c.join()!==H){tfbCss();e.classList.add('tfbo');for(const z of c)e.classList.add('tfb-'+z)}if(h>V.th)tfbVm(e,h)}}
  /* the separate Compact layout: the tall header is built with the Normal one (see the lfPtHdrs wrapper) */
  const ids=UI.hczCmp?tfbIds():'';if(ids!==TFB.ids){TFB.ids=ids;if(!TFB.rq)TFB.rq=setTimeout(()=>{TFB.rq=0;try{if(window.MXK_HOOKS)MXK_HOOKS.hdrOnly(renderHeaders);else renderHeaders()}catch(e){console.error('task TFB headers',e)}},0)}}
/* the level meter spans every control row the tall header shows, so it grows with the track (the meter fit then sets its height) */
function tfbVm(e,h){const vm=e.querySelector('.zw>.vm');if(!vm)return;const g=vm.style.gridRow||'',m=/^(\d+)\s*\/\s*span\s+(\d+)$/.exec(g.trim());
  if(!h){if(vm.dataset.tfbR){if(m)vm.style.setProperty('grid-row',m[1]+' / span '+vm.dataset.tfbR,'important');delete vm.dataset.tfbR;try{hmfZw(vm.parentElement)}catch(x){}try{GMCH.geoDirty=true}catch(x){}}return}
  if(!m)return;let zp=21;try{zp=UFSM.zp||ufSmZp()}catch(x){}const rows=Math.max(1,Math.floor((h-3)/zp)),want=Math.max(+m[2],rows-(+m[1])+1);if(want===+m[2])return;
  if(!vm.dataset.tfbR)vm.dataset.tfbR=m[2];vm.style.setProperty('grid-row',m[1]+' / span '+want,'important');try{hmfZw(vm.parentElement)}catch(x){}try{GMCH.geoDirty=true}catch(x){}}
{const _d=drawArr;drawArr=function(){const r=_d.apply(this,arguments);try{tfbSync()}catch(e){console.error('task TFB',e)}return r}}
{const _r=renderHeaders;renderHeaders=function(){TFB.ids=UI.hczCmp?tfbIds():'';const r=_r.apply(this,arguments);TFB.k=null;return r}}
/* Per-track path: tall headers join it and are built with the Normal layout */
{const _h=lfPtHdrs;lfPtHdrs=function(){const o=_h.apply(this,arguments);if(!TFB.ids||!UI.hczCmp)return o;const have=new Set(o.map(x=>x[0]));
  for(const h of hdrin.querySelectorAll('.hdr')){if(have.has(h)||TFB.ids.indexOf(h.dataset.id+',')<0)continue;const t=trkById(h.dataset.id);if(t&&TFB.ids.split(',').includes(String(t.id)))o.push([h,t])}return o}}
{const _p=lfPtHdrRun;lfPtHdrRun=function(t,fn){if(TFB.ids&&UI.hczCmp&&!LFHG.hdrAs&&t&&TFB.ids.split(',').includes(String(t.id))){LFHG.hdrAs='norm';try{return _p.apply(this,arguments)}finally{LFHG.hdrAs=null}}return _p.apply(this,arguments)}}
window.TFB_HOOKS={state:()=>({on:tfbOn(),tall:TFB.els.filter(e=>e.classList.contains('tfbo')).map(e=>({id:e.dataset.id,cls:[...e.classList].filter(c=>c.startsWith('tfb'))})),rules:TFB.rules,ids:TFB.ids})};
/* ===== end task TFB ===== */
