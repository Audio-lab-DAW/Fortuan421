/* ===== task VRC (Ilja, 16 Dec 2026: "like Bitwig"): a VST3 device shows every parameter of the plug-in (pages, search) with
   its presets at the top left (only when the plug-in offers presets), and a header button on the left shows / hides the
   plug-in's own window. Needs 421Thalamus 1.55 (plugparams, plugset, plugvals, plugpreset and the 'plug' event).
   Values the plug-in changes itself (its window, a preset) come back on its gesture / restart events: while a gesture runs
   the panel reads them at most 30 times a second through the frame batch, otherwise only on the 2 s status. Nothing runs
   while no VST3 device is on screen. Off: UI.vrcOff=true (the old panel). Stage 2 / 3 add Remote Controls and Modulators. */
const VRC={k:new Map(),busy:new Set(),poll:new Set(),act:new Set(),q:new Map(),qf:0,old:false,lt:0,loop:0,find:new Map()};
function vrcOn(){try{return UI.vrcOff!==true}catch(e){return true}}
function vrcEsc(s){try{return CSS.escape(s)}catch(e){return String(s).replace(/["\\]/g,'\\$&')}}
function vrcSpOf(key){for(const x of(typeof nbVstInProject==='function'?nbVstInProject():[]))if(x.sp&&x.sp.key===key)return x;return null}
function vrcTxt(d,id,v){const t=d.t.get(id);if(t&&Math.abs(t[0]-v)<1e-6&&t[1])return t[1];const p=d.by.get(id);return p&&p.s>0&&p.s<=1?(v>=.5?'On':'Off'):Math.round(v*100)+'%'}
function vrcSpec(d,p){const st=p.s>0?p.s:0;return{n:v=>clamp(+v||0,0,1),v:n=>{n=clamp(n,0,1);return st?Math.round(n*st)/st:n},f:v=>vrcTxt(d,p.id,v),d:p.d,bi:false}}
function vrcInner(key){const sp=vrcSpOf(key);
  if(!nbApi())return'<small class="vrcm">The plug-in\'s parameters show in the desktop app with 421Thalamus.</small>';
  if(!NBE.on)return'<small class="vrcm">Turn on View > Play Through 421Thalamus to see and change the plug-in\'s parameters here.</small>';
  if(VRC.old)return'<small class="vrcm">Update Fortuan to see the plug-in\'s parameters and presets here (needs 421Thalamus 1.55, in the next app build).</small>';
  const d=VRC.k.get(key);if(!d){vrcFetch(key);return'<small class="vrcm">Reading the plug-in\'s parameters…</small>'}
  if(!d.ps.length)return'<small class="vrcm">This plug-in shows no parameters to the host. Use its own window.</small>';
  const q=(VRC.find.get(key)||'').trim().toLowerCase(),PER=48;let L=d.ps;if(q)L=L.filter(p=>p.n.toLowerCase().includes(q));
  const pages=Math.max(1,Math.ceil(L.length/PER));UI.vrcPg=UI.vrcPg||{};let pg=Math.min(UI.vrcPg[key]||0,pages-1);if(q)pg=0;
  const pre=d.pr.length?`<label class="vrcpre" title="The plug-in's presets: pick one to load it">Preset <select data-vrcpre="${esc(key)}"><option value="-1"${sp&&sp.sp.vrcPre>=0?'':' selected'}>${d.pr.length} presets…</option>${d.pr.map(x=>`<option value="${x.i}"${sp&&sp.sp.vrcPre===x.i?' selected':''}>${esc(x.n)}</option>`).join('')}</select></label>`:'';
  const tabs=pages>1?`<span class="vrctb" role="tablist">${Array.from({length:pages},(_,i)=>`<button role="tab" data-vrcpg="${i}" class="${i===pg?'on':''}" title="Parameters ${i*PER+1} to ${Math.min(L.length,(i+1)*PER)}">${i*PER+1}–${Math.min(L.length,(i+1)*PER)}</button>`).join('')}</span>`:'';
  const g=L.slice(pg*PER,pg*PER+PER).map(p=>ctl('hb','fx:vrc:'+key+':'+p.id,p.n+(p.u?' ('+p.u+')':''),vrcSpec(d,p),()=>d.v.get(p.id)??p.v,v=>{d.v.set(p.id,v);vrcQueue(key,p.id,v)})).join('');
  return`<div class="vrct">${pre}${tabs}<input class="vrcq" type="search" placeholder="Find" value="${esc(VRC.find.get(key)||'')}" aria-label="Find a parameter"><small class="vrcn">${L.length} of ${d.ps.length}</small></div><div class="vrcg">${g||'<small class="vrcm">No parameter has that name.</small>'}</div>`}
function vrcSide(sp,shown){if(!sp||!sp.key)return'';return`<div class="spside vrcs" data-vrck="${esc(sp.key)}"${shown?'':' hidden'}>${vrcInner(sp.key)}</div>`}
function vrcFill(key){for(const el of document.querySelectorAll(`.vrcs[data-vrck="${vrcEsc(key)}"]`)){el.innerHTML=vrcInner(key);try{paintAll(el)}catch(e){}}}
async function vrcFetch(key){const A=nbApi();if(!A||!NBE.on||!NBE.ready||VRC.busy.has(key))return;VRC.busy.add(key);
  try{const r=await A.cmd('plugparams',{key});
    if(r&&r.ok){const ps=(r.params||[]).filter(p=>!p.byp);const d={ps,pr:r.presets||[],by:new Map(ps.map(p=>[p.id,p])),v:new Map(ps.map(p=>[p.id,p.v])),t:new Map(ps.map(p=>[p.id,[p.v,p.t]]))};VRC.k.set(key,d);vrcFill(key)}
    else if(r&&/unknown|not allowed|not a command|no such command/i.test(String(r.error||''))){VRC.old=true;vrcFill(key)}}
  catch(e){if(/not allowed|unknown/i.test(String(e&&e.message||e)))VRC.old=true;vrcFill(key)}
  finally{VRC.busy.delete(key)}}
function vrcApply(key,vals){const d=VRC.k.get(key);if(!d||!Array.isArray(vals))return;
  for(const x of vals){if(!Array.isArray(x))continue;const[id,v,t]=x;d.v.set(id,+v);d.t.set(id,[+v,t||'']);
    const el=document.querySelector(`[data-c="${vrcEsc('fx:vrc:'+key+':'+id)}"]`);if(el)try{paintCtl(el)}catch(e){}}}
/* knob moves from the panel: one plugset per plug-in per frame, the answer brings the plug-in's own texts */
function vrcQueue(key,id,v){let m=VRC.q.get(key);if(!m)VRC.q.set(key,m=new Map());m.set(id,v);if(!VRC.qf)VRC.qf=requestAnimationFrame(vrcFlush)}
function vrcFlush(){VRC.qf=0;const A=nbApi();const Q=[...VRC.q];VRC.q.clear();if(!A||!NBE.on)return;
  for(const[key,m]of Q)A.cmd('plugset',{key,list:JSON.stringify([...m].map(([i,v])=>[i,+v]))}).then(r=>{if(r&&r.ok)vrcApply(key,r.vals)}).catch(()=>{})}
async function vrcPoll(key){const A=nbApi();if(!A||!NBE.on||!NBE.ready||VRC.poll.has(key)||!VRC.k.has(key))return;VRC.poll.add(key);
  try{const r=await A.cmd('plugvals',{key});if(r&&r.ok&&!r.same)vrcApply(key,r.vals)}catch(e){}finally{VRC.poll.delete(key)}}
/* while the plug-in's own window has a control held, its values are read at most 30 a second (the one frame batch) */
const vrcTick=pcuCap(()=>{for(const k of VRC.act)vrcPoll(k)},33);
function vrcLoop(){VRC.loop=0;if(!VRC.act.size)return;vrcTick();VRC.loop=requestAnimationFrame(vrcLoop)}
function vrcShown(){return new Set([...document.querySelectorAll('.vrcs[data-vrck]')].map(e=>e.dataset.vrck))}
try{const A=nbApi();if(A&&A.on)A.on(e=>{if(!e||!vrcOn())return;
  if(e.ev==='plug'&&e.key){const k=String(e.key);if(!VRC.k.has(k))return;
    if(e.k==='begin'){if(!vrcShown().has(k))return;VRC.act.add(k);if(!VRC.loop)VRC.loop=requestAnimationFrame(vrcLoop)}
    else{if(e.k==='end')VRC.act.delete(k);vrcPoll(k)}}
  if(e.ev==='editor'&&e.key&&e.open===false)requestAnimationFrame(()=>vrcWinPaint())})}catch(e){}
/* the 2 s status: a quiet check of the shown plug-ins (plug-ins that never report gestures), and a first read once the engine runs */
try{const _rfV=nbVbRefresh;nbVbRefresh=function(){const r=_rfV.apply(this,arguments);try{if(vrcOn())for(const k of vrcShown()){if(VRC.k.has(k))vrcPoll(k);else if(!VRC.busy.has(k))vrcFill(k)}vrcWinPaint()}catch(e){}return r}}catch(e){}
/* the header: show / hide the plug-in's window, on the left (stage 2 and 3 add Remote Controls and Modulators here for every device) */
const VRC_WIC='<svg viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round" aria-hidden="true"><rect x="2" y="3" width="12" height="10" rx="1.6"/><path d="M2 6h12"/></svg>';
function vrcWinOpen(key){try{return!!(NBF&&NBF.m&&NBF.m.has(key))}catch(e){return false}}
function vrcHead(t,sp,fi){if(!sp||!sp.key||!t||!S.tracks.includes(t))return'';const o=vrcWinOpen(sp.key);
  return`<span class="vrchb"><button class="vrcw${o?' on':''}" data-vrcw="${esc(String(t.id))}" data-vrcf="${esc(String(fi))}" data-vrcwk="${esc(sp.key)}" aria-pressed="${o}" title="${o?'Hide':'Show'} the plug-in's own window"${NBE.on?'':' disabled'}>${VRC_WIC}</button></span>`}
function vrcWinPaint(){for(const b of document.querySelectorAll('[data-vrcwk]')){const o=vrcWinOpen(b.dataset.vrcwk);b.classList.toggle('on',o);b.setAttribute('aria-pressed',String(o));b.title=(o?'Hide':'Show')+' the plug-in\'s own window';b.disabled=!NBE.on}}
function vrcDev(h,t,sp,fi,shown){if(typeof h!=='string'||!vrcOn())return h;
  h=h.replace(/<button data-nbvw="[^"]*" data-nbvf="[^"]*"[^>]*>Open window<\/button>/,'');
  const i=h.indexOf('<div class="devh">');if(i>=0){const j=i+'<div class="devh">'.length;h=h.slice(0,j)+vrcHead(t,sp,fi)+h.slice(j)}
  h=h.replace('<div class="fxsl"></div>','');
  const e=h.lastIndexOf('</div></div>');if(e<0)return h;return h.slice(0,e)+vrcSide(sp,shown)+h.slice(e)}
try{const _idV=instDevHtml;instDevHtml=function(t,kn0){const h=_idV.apply(this,arguments);const I=t&&t.inst;if(!I||!(I.preset==='vst3'||I.nbv)||!I.vst3)return h;
  const s=h.indexOf('<div class="dev nbvdev');if(s<0)return h;return h.slice(0,s)+vrcDev(h.slice(s),t,I.vst3,'inst',true)}}catch(e){}
try{const _fdV=fxDevHtml;fxDevHtml=function(t,f,kn){const h=_fdV.apply(this,arguments);if(!f||f.type!=='vst3'||!f.p||!f.p.key)return h;return vrcDev(h,t,f.p,f.id,f.kOpen!==false)}}catch(e){}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-vrcw]');if(!b)return;e.stopPropagation();e.preventDefault();
  const x=vrcSpOf(b.dataset.vrcwk);if(!x)return;if(vrcWinOpen(x.sp.key)){try{nbPfDrop(x.sp.key,true)}catch(er){}vrcWinPaint();return}
  b.disabled=true;Promise.resolve(nbVstWin(x.sp)).finally(()=>{b.disabled=false;vrcWinPaint()})},true);
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.vrcs [data-vrcpg]');if(!b)return;e.stopPropagation();const k=b.closest('.vrcs').dataset.vrck;UI.vrcPg=UI.vrcPg||{};UI.vrcPg[k]=+b.dataset.vrcpg;try{saveUI()}catch(er){}vrcFill(k)},true);
document.addEventListener('input',e=>{const q=e.target.closest&&e.target.closest('.vrcs .vrcq');if(!q)return;const k=q.closest('.vrcs').dataset.vrck,pos=q.selectionStart;VRC.find.set(k,q.value);vrcFill(k);
  const n=document.querySelector(`.vrcs[data-vrck="${vrcEsc(k)}"] .vrcq`);if(n){n.focus();try{n.setSelectionRange(pos,pos)}catch(er){}}},true);
document.addEventListener('keydown',e=>{if(e.target&&e.target.closest&&e.target.closest('.vrcs .vrcq'))e.stopPropagation()},true);   /* typing a name is not a shortcut */
document.addEventListener('change',async e=>{const s=e.target.closest&&e.target.closest('[data-vrcpre]');if(!s)return;e.stopPropagation();const key=s.dataset.vrcpre,i=+s.value,A=nbApi();if(i<0||!A)return;
  const r=await A.cmd('plugpreset',{key,i}).catch(er=>({ok:false,error:String(er)}));const x=vrcSpOf(key);
  if(r&&r.ok){if(x)x.sp.vrcPre=i;vrcApply(key,r.vals);const d=VRC.k.get(key),p=d&&d.pr.find(y=>y.i===i);try{toast((p?p.n:'Preset')+' loaded.')}catch(er){}}
  else{try{toast('The preset did not load'+(r&&r.error?': '+r.error:'')+'.')}catch(er){}}},true);
(function(){const st=document.createElement('style');st.id='vrcCss';st.textContent=`
.vrcs{display:flex;flex-direction:column;gap:5px;min-width:430px;max-width:660px;min-height:0;overflow:hidden;padding:2px 4px 4px}
.vrcs[hidden]{display:none}
.dfs:has(>.dfc>.vrcs){align-self:stretch;max-height:100%;min-height:0}.nbvdev>.devb:has(.vrcs){align-items:stretch!important}.nbvdev>.devb:has(.vrcs)>.dfv{align-self:center}
.vrct{display:flex;align-items:center;gap:6px;flex-wrap:wrap;font-size:var(--fs1,11px)}
.vrcpre{display:flex;align-items:center;gap:4px;opacity:.95}.vrcpre select{max-width:190px}
.vrctb{display:flex;gap:2px;overflow-x:auto;max-width:280px;scrollbar-width:none}.vrctb button{padding:1px 6px;font-size:var(--fs1,11px);white-space:nowrap}.vrctb button.on{background:var(--acc,#4cc9f0);color:#000}
.vrcq{width:90px;font-size:var(--fs1,11px)}.vrcn{opacity:.55;margin-left:auto}
.vrcg{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:3px 8px;overflow-y:auto;min-height:0;flex:1;align-content:start}
.vrcg .hb{min-width:0}.vrcm{opacity:.65;padding:6px 2px;max-width:420px}
.vrchb{display:inline-flex;gap:2px;margin-right:4px;flex:none}
.vrchb button{display:inline-flex;align-items:center;justify-content:center;width:22px;height:20px;padding:0}
.vrchb button.on{color:var(--acc,#4cc9f0)}
body.fxmin .vrcs{gap:3px}`;document.head.appendChild(st)})();
/* ===== end task VRC ===== */
