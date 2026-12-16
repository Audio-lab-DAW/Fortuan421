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

/* ----- task VRC stage 2 (Ilja: "like remote controls on Bitwig ... you can just map any parameter"): every device gets a
   Remote Controls button on its left rail. Open, the device's picture side shows one page of 8 knobs; each knob drives
   the device parameter it is mapped to (same value, same undo, automation and modulation land on the real parameter).
   Pages: tabs 1, 2, 3 … and ＋; right-click a tab to rename or remove it. A free knob: click it, then click or touch any
   control of the device. Right-click a knob: map again / clear. A new set starts with the device's first 8 controls.
   Data on the device: (f or t.inst).rc = {pg, open, pages:[{n, s:[cid|null ×8]}]}. Off: UI.vrcRcOff=true. */
const RC={map:null};
function rcOn(){try{return vrcOn()&&UI.vrcRcOff!==true}catch(e){return false}}
function rcObj(t,fid){if(!t)return null;if(fid==='inst')return t.inst||null;return(t.fx||[]).find(x=>String(x.id)===String(fid))||null}
function rcCids(h){const o=[];const re=/data-c="([^"]+)"/g;let m;while((m=re.exec(h)))if(!/^fx:(rc|vrc):/.test(m[1])&&!o.includes(m[1])&&CT.has(m[1]))o.push(m[1]);return o}
function rcEnsure(D,h,fid,vst){if(D.rc&&Array.isArray(D.rc.pages)&&D.rc.pages.length)return D.rc;
  let L=rcCids(h);if(vst){const d=VRC.k.get(vst.key);if(d)L=d.ps.filter(p=>!p.ro).slice(0,8).map(p=>'fx:vrc:'+vst.key+':'+p.id)}
  D.rc={pg:0,open:false,pages:[{n:'Page 1',s:Array.from({length:8},(_,i)=>L[i]||null)}]};return D.rc}
/* the control a slot drives: the device's own entry, or a VST3 parameter from the cache (not on the shown page) */
function rcTarget(cid){if(!cid)return null;const C=CT.get(cid);if(C)return C;const m=/^fx:vrc:(.+):(\d+)$/.exec(cid);if(!m)return null;const d=VRC.k.get(m[1]),p=d&&d.by.get(+m[2]);if(!p)return null;
  return{kind:'kn',label:p.n,spec:vrcSpec(d,p),get:()=>d.v.get(p.id)??p.v,set:v=>{d.v.set(p.id,v);vrcQueue(m[1],p.id,v)}}}
function rcLabel(cid){const C=rcTarget(cid);return C?String(C.label||'').replace(/\s*\(.*\)$/,''):''}
function rcPanel(t,D,fid,h,vst){const R=rcEnsure(D,h,fid,vst),pg=Math.min(R.pg||0,R.pages.length-1),P=R.pages[pg];
  const knobs=P.s.map((cid,i)=>{const C=rcTarget(cid),mp=RC.map&&RC.map.t===t.id&&RC.map.f===String(fid)&&RC.map.i===i;
    if(!C)return`<button class="rcfree${mp?' on':''}" data-rcslot="${i}" title="Free knob: click, then click any control of this device to map it">${mp?'Click a control…':'＋'}</button>`;
    return`<div class="rck${mp?' on':''}" data-rcslot="${i}">${ctl('kn','fx:rc:'+fid+':'+i,rcLabel(cid)||('Knob '+(i+1)),C.spec,C.get,v=>{C.set(v);const o=document.querySelector(`[data-c="${vrcEsc(cid)}"]`);if(o)try{paintCtl(o)}catch(e){}},C.after)}</div>`}).join('');
  const tabs=R.pages.map((x,i)=>`<button data-rcpg="${i}" class="${i===pg?'on':''}" title="${esc(x.n)} · right-click to rename or remove">${i+1}</button>`).join('')+`<button data-rcpg="add" title="Add a page of 8 knobs">＋</button>`;
  return`<div class="rcp" data-rct="${esc(String(t.id))}" data-rcf="${esc(String(fid))}"><div class="rcph"><b title="Remote Controls: 8 knobs, each mapped to any parameter of this device">${esc(P.n)}</b><span class="rctb">${tabs}</span></div><div class="rcg">${knobs}</div></div>`}
const VRC_RIC='<svg viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" stroke-width="1.4" aria-hidden="true"><circle cx="4.5" cy="5" r="2.2"/><circle cx="11.5" cy="5" r="2.2"/><circle cx="4.5" cy="11.5" r="2.2"/><circle cx="11.5" cy="11.5" r="2.2"/><path d="M4.5 5V3.2M11.5 5l1.2-1.2M4.5 11.5l-1.3 1.2M11.5 11.5h1.8" stroke-linecap="round"/></svg>';
function rcBtn(t,fid,D){const o=!!(D&&D.rc&&D.rc.open);return`<button class="vrcr${o?' on':''}" data-vrcr="${esc(String(t.id))}" data-vrcf="${esc(String(fid))}" aria-pressed="${o}" title="${o?'Hide':'Show'} Remote Controls (8 knobs you map to any parameter)">${VRC_RIC}</button>`}
/* puts the rail button in, and the panel as the device body's first piece (the picture side) */
function rcDev(h,t,fid,vst){if(typeof h!=='string'||!rcOn()||!t||!S.tracks.includes(t))return h;const D=rcObj(t,fid);if(!D)return h;
  const i=h.indexOf('<div class="devh">');if(i<0)return h;const j=i+'<div class="devh">'.length;
  const k=h.indexOf('<span class="vrchb">',j);
  if(k===j){const e=h.indexOf('</span>',k);h=h.slice(0,e)+rcBtn(t,fid,D)+h.slice(e)}else h=h.slice(0,j)+`<span class="vrchb">${rcBtn(t,fid,D)}</span>`+h.slice(j);
  if(!(D.rc&&D.rc.open))return h;
  const b=h.indexOf('<div class="devb"');if(b<0)return h;const c=h.indexOf('>',b)+1;
  h=h.slice(0,c)+rcPanel(t,D,fid,h,vst)+h.slice(c);return h.replace(/<div class="dev([ "])/,'<div class="dev rcon$1')}
try{const _idR=instDevHtml;instDevHtml=function(t,kn0){const h=_idR.apply(this,arguments);try{const I=t&&t.inst;if(!I)return h;const s=h.search(/<div class="dev[ "]/);if(s<0)return h;
  return h.slice(0,s)+rcDev(h.slice(s),t,'inst',I.preset==='vst3'&&I.vst3?I.vst3:null)}catch(e){return h}}}catch(e){}
try{const _fdR=fxDevHtml;fxDevHtml=function(t,f,kn){const h=_fdR.apply(this,arguments);try{return f?rcDev(h,t,f.id,f.type==='vst3'&&f.p&&f.p.key?f.p:null):h}catch(e){return h}}}catch(e){}
/* automation, modulation and MIDI learn on a remote knob go to the parameter it drives */
try{const _c2R=ct2pa;ct2pa=function(cid,t){if(cid&&cid.startsWith('fx:rc:')&&t){const m=/^fx:rc:(.+):(\d)$/.exec(cid),D=m&&rcObj(t,m[1]),P=D&&D.rc&&D.rc.pages[D.rc.pg||0],c=P&&P.s[+m[2]];if(c)return _c2R.call(this,c,t)}return _c2R.apply(this,arguments)}}catch(e){}
function rcFind(el){const p=el.closest('.rcp,.dev');if(!p)return null;const r=el.closest('.rcp');let tid,fid;
  if(r){tid=r.dataset.rct;fid=r.dataset.rcf}else{const b=p.querySelector('[data-vrcr]');if(!b)return null;tid=b.dataset.vrcr;fid=b.dataset.vrcf}
  const t=S.tracks.find(x=>String(x.id)===tid),D=rcObj(t,fid);return D?{t,fid:String(fid),D}:null}
function rcEdit(){try{changed(false)}catch(e){}try{renderFx()}catch(e){}}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-vrcr]');if(!b)return;e.stopPropagation();e.preventDefault();
  const t=S.tracks.find(x=>String(x.id)===b.dataset.vrcr),D=rcObj(t,b.dataset.vrcf);if(!D)return;if(!D.rc){const dv=b.closest('.dev');rcEnsure(D,dv?dv.outerHTML:'',b.dataset.vrcf,null)}D.rc.open=!D.rc.open;RC.map=null;document.body.classList.remove('rcmap');rcEdit()},true);
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.rcp [data-rcpg]');if(!b)return;e.stopPropagation();const x=rcFind(b);if(!x)return;const R=x.D.rc;
  if(b.dataset.rcpg==='add'){try{pushUndo()}catch(er){}R.pages.push({n:'Page '+(R.pages.length+1),s:Array(8).fill(null)});R.pg=R.pages.length-1}else R.pg=+b.dataset.rcpg;RC.map=null;rcEdit()},true);
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.rcp .rcfree');if(!b)return;e.stopPropagation();const x=rcFind(b);if(!x)return;const i=+b.closest('[data-rcslot]').dataset.rcslot;
  RC.map=RC.map&&RC.map.t===x.t.id&&RC.map.f===x.fid&&RC.map.i===i?null:{t:x.t.id,f:x.fid,i};document.body.classList.toggle('rcmap',!!RC.map);renderFx();if(RC.map)try{toast('Now click any control of this device. Esc cancels.')}catch(er){}},true);
/* map mode: the next control touched in the same device is taken (it does not move) */
document.addEventListener('pointerdown',e=>{if(!RC.map)return;const k=e.target.closest&&e.target.closest('[data-c]');const inP=e.target.closest&&e.target.closest('.rcp');
  if(k&&!inP&&!/^fx:rc:/.test(k.dataset.c)){const dv=k.closest('.dev'),b=dv&&dv.querySelector('[data-vrcr]');e.preventDefault();e.stopImmediatePropagation();
    if(!b||b.dataset.vrcr!==String(RC.map.t)||b.dataset.vrcf!==RC.map.f){try{toast('Pick a control of the same device.')}catch(er){}return}
    const t=S.tracks.find(x=>x.id===RC.map.t),D=rcObj(t,RC.map.f);if(D&&D.rc){try{pushUndo()}catch(er){}const P=D.rc.pages[D.rc.pg||0];P.s[RC.map.i]=k.dataset.c}
    RC.map=null;document.body.classList.remove('rcmap');rcEdit();return}
  if(!inP&&!(e.target.closest&&e.target.closest('.vrcs .vrct'))){RC.map=null;document.body.classList.remove('rcmap');renderFx()}},true);
document.addEventListener('keydown',e=>{if(RC.map&&e.key==='Escape'){RC.map=null;document.body.classList.remove('rcmap');renderFx();e.stopPropagation()}},true);
document.addEventListener('contextmenu',e=>{const s=e.target.closest&&e.target.closest('.rcp [data-rcslot],.rcp [data-rcpg]');if(!s)return;e.preventDefault();e.stopPropagation();const x=rcFind(s);if(!x)return;const R=x.D.rc;
  if(s.dataset.rcpg!=null){const i=+s.dataset.rcpg;if(!(i>=0))return;const P=R.pages[i];
    openMenu(e.clientX,e.clientY,[{head:P.n},{label:'Rename page…',act:()=>{R.pg=i;renderFx();const b=document.querySelector(`.rcp[data-rct="${vrcEsc(String(x.t.id))}"][data-rcf="${vrcEsc(x.fid)}"] .rcph b`);if(!b)return;b.contentEditable='true';b.focus();try{document.getSelection().selectAllChildren(b)}catch(er){}
      const done=ok=>{b.onblur=b.onkeydown=null;const n=b.textContent.trim().slice(0,24);if(ok&&n&&n!==P.n){P.n=n;rcEdit()}else renderFx()};b.onkeydown=k=>{k.stopPropagation();if(k.key==='Enter'){k.preventDefault();done(true)}else if(k.key==='Escape')done(false)};b.onblur=()=>done(true)}},...(R.pages.length>1?[{label:'Remove page',act:()=>{try{pushUndo()}catch(er){}R.pages.splice(i,1);R.pg=Math.max(0,Math.min(R.pg,R.pages.length-1));rcEdit()}}]:[])]);return}
  const i=+s.dataset.rcslot,P=R.pages[R.pg||0];
  openMenu(e.clientX,e.clientY,[{head:'Knob '+(i+1)+(P.s[i]?' · '+rcLabel(P.s[i]):'')},{label:'Map to another control…',act:()=>{RC.map={t:x.t.id,f:x.fid,i};document.body.classList.add('rcmap');renderFx()}},...(P.s[i]?[{label:'Clear',act:()=>{try{pushUndo()}catch(er){}P.s[i]=null;rcEdit()}}]:[])])},true);
(function(){const st=document.createElement('style');st.id='rcCss';st.textContent=`
.rcp{display:flex;flex-direction:column;gap:4px;padding:2px 6px;min-width:262px}
.rcph{display:flex;align-items:center;gap:6px;font-size:var(--fs1,11px)}.rcph b{flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;opacity:.85}
.rctb{display:flex;gap:2px}.rctb button{min-width:20px;height:18px;padding:0 4px;font-size:var(--fs1,11px)}.rctb button.on{background:var(--acc,#4cc9f0);color:#000}
.rcg{display:grid;grid-template-columns:repeat(4,60px);grid-auto-rows:minmax(74px,auto);gap:2px 4px;justify-content:start}
.rcg .kn{width:60px}.rck.on .kn{outline:2px dashed var(--acc,#4cc9f0)}
.rcfree{width:60px;height:70px;border:1px dashed rgba(255,255,255,.22)!important;background:transparent!important;opacity:.7;font-size:var(--fs1,11px);white-space:normal;line-height:1.2}
.rcfree.on{border-color:var(--acc,#4cc9f0)!important;opacity:1}
.dev.rcon .dfv>:not(.rcp){display:none!important}.dev.rcon .dfv{justify-content:flex-start}
body.rcmap #fxin .dev [data-c]:not([data-c^="fx:rc:"]){outline:2px dashed var(--acc,#4cc9f0);outline-offset:2px;cursor:crosshair!important}`;document.head.appendChild(st)})();

/* ----- task VRC stage 3 (Ilja: "a modulator button as well for each device ... instead of having the modulators at the
   beginning of the devices. So each device has their own modulator panel built in"): the column of modulators at the
   start of the chain is gone; every device has a Modulators button on its left rail (lit with the count when it has
   some) that shows / hides its own modulator panel, joined to the device's left side. A modulator belongs to the device
   it was added on (m.dev = 'inst' or the effect's id); older ones go to the device of their first target. The panel is
   the same modulator engine and cards (modColHtml / modCard / modWire / modTick): add, 🎯 map, depth, on/off, remove.
   Macros keep their own device. Off: UI.vrcModOff=true (the old column). */
function mdOn(){try{return vrcOn()&&UI.vrcModOff!==true}catch(e){return false}}
function mdDevOf(t,m){const has=id=>id==='inst'?!!t.inst:(t.fx||[]).some(f=>String(f.id)===String(id));
  if(m.dev!=null&&has(String(m.dev)))return String(m.dev);
  for(const r of m.routes||[]){const p=String(r.pid||'').split(':');if(p[0]==='f'&&p[1]===String(t.id)&&has(p[2]))return p[2];if((p[0]==='i'||p[0]==='c')&&p[1]===String(t.id)&&t.inst)return'inst'}
  return t.inst?'inst':((t.fx||[])[0]?String(t.fx[0].id):'inst')}
function mdTag(t){if(!t||t.kind==='master')return;for(const m of t.mods||[])if(m.dev==null||!(m.dev==='inst'?t.inst:(t.fx||[]).some(f=>String(f.id)===String(m.dev)))){m.dev=VRC.modDev!=null?VRC.modDev:mdDevOf(t,m)}VRC.modDev=null}
const VRC_MIC='<svg viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" aria-hidden="true"><path d="M1.5 8c1.6-5 3.4-5 5 0s3.4 5 5 0 2.2-3 3-2"/></svg>';
function mdObj(t,fid){return rcObj(t,fid)}
function mdBtn(t,fid,D){const n=(t.mods||[]).filter(m=>mdDevOf(t,m)===String(fid)).length,o=!!(D&&D.modOpen);
  return`<button class="vrcm2${o?' on':''}${n?' has':''}" data-vrcm="${esc(String(t.id))}" data-vrcf="${esc(String(fid))}" aria-pressed="${o}" title="${o?'Hide':'Show'} this device's modulators${n?' ('+n+')':''}">${VRC_MIC}${n?`<i>${n}</i>`:''}</button>`}
function mdPanel(t,fid){const F=Object.create(t);F.mods=(t.mods||[]).filter(m=>mdDevOf(t,m)===String(fid));let c=false;try{c=UI.modC;UI.modC=false}catch(e){}
  let h='';try{h=modColHtml(F)}finally{try{UI.modC=c}catch(e){}}
  return h.replace('<div class="dev modcol',`<div data-mdf="${esc(String(fid))}" class="dev modcol vrcmod`)}
function mdDev(h,t,fid){if(typeof h!=='string'||!mdOn()||!t||t.kind==='master'||!S.tracks.includes(t))return h;const D=mdObj(t,fid);if(!D)return h;
  const i=h.indexOf('<span class="vrchb">');if(i>=0){const e=h.indexOf('</span>',i);h=h.slice(0,e)+mdBtn(t,fid,D)+h.slice(e)}
  else{const a=h.indexOf('<div class="devh">');if(a<0)return h;const j=a+'<div class="devh">'.length;h=h.slice(0,j)+`<span class="vrchb">${mdBtn(t,fid,D)}</span>`+h.slice(j)}
  if(!D.modOpen)return h;if(UI.mdInOff!==true){const k=h.search(/<div class="devb[ "]/);if(k>=0)return h.slice(0,k)+mdIn(t,fid)+h.slice(k)}
  return mdPanel(t,fid)+h}
try{const _idM=instDevHtml;instDevHtml=function(t,kn0){const h=_idM.apply(this,arguments);try{if(!t||!t.inst)return h;mdTag(t);const s=h.search(/<div class="dev[ "]/);if(s<0)return h;return h.slice(0,s)+mdDev(h.slice(s),t,'inst')}catch(e){return h}}}catch(e){}
try{const _fdM=fxDevHtml;fxDevHtml=function(t,f,kn){const h=_fdM.apply(this,arguments);try{if(!f)return h;mdTag(t);return mdDev(h,t,f.id)}catch(e){return h}}}catch(e){}
/* the chain no longer starts with the modulators column (Macros stay) */
try{const _mcM=modColHtml;modColHtml=function(t){if(mdOn()&&!(t&&Object.getPrototypeOf(t)!==Object.prototype&&S.tracks.includes(Object.getPrototypeOf(t))))return'';return _mcM.apply(this,arguments)}}catch(e){}
/* every panel gets the modulator engine's own wiring (modWire wires the first '#fxin .modcol' it finds; the others are
   hidden from it for that one call) */
try{const _rfM=renderFx;renderFx=function(){const r=_rfM.apply(this,arguments);try{if(mdOn()){const L=[...document.querySelectorAll('#fxin .modcol.vrcmod')];for(const el of L){if(el._w)continue;
    const others=L.filter(x=>x!==el&&!x._w);for(const o of others)o.classList.remove('modcol');try{modWire()}finally{for(const o of others)o.classList.add('modcol')}}}}catch(e){}return r}}catch(e){}
/* the scopes of every panel (modPaint draws the first one); colours from the modulator kind, no style reads */
try{const _mpM=modPaint;modPaint=function(){const r=_mpM.apply(this,arguments);if(!mdOn())return r;const L=document.querySelectorAll('#fxin .modcol.vrcmod');if(L.length<2)return r;
  for(let k=1;k<L.length;k++)for(const cv of L[k].querySelectorAll('.mcard canvas.mscope')){const card=cv.closest('.mcard'),id=card.dataset.mid,H=MOD.hist.get(id)||[],{g,w,h}=fit(cv);
    let c='#4cc9f0';try{const f=modFind(id);if(f&&MODT[f.m.type])c=MODT[f.m.type].c}catch(e){}
    g.clearRect(0,0,w,h);g.fillStyle='rgba(255,255,255,.06)';g.fillRect(0,h/2,w,1);g.strokeStyle=c;g.lineWidth=1.6;g.beginPath();H.forEach((v,i)=>{const x=i/119*w,y=h/2-v*(h/2-3);i?g.lineTo(x,y):g.moveTo(x,y)});g.stroke()}
  return r}}catch(e){}
document.addEventListener('click',e=>{const a=e.target.closest&&e.target.closest('.vrcmod [data-mo="add"]');if(a){VRC.modDev=a.closest('.vrcmod').dataset.mdf;return}
  const b=e.target.closest&&e.target.closest('[data-vrcm]');if(!b)return;e.stopPropagation();e.preventDefault();
  const t=S.tracks.find(x=>String(x.id)===b.dataset.vrcm),D=mdObj(t,b.dataset.vrcf);if(!D)return;D.modOpen=!D.modOpen;rcEdit()},true);
(function(){const st=document.createElement('style');st.id='mdCss';st.textContent=`
#fxin .modcol.vrcmod{margin-right:-6px;border-top-right-radius:0;border-bottom-right-radius:0;border-right-color:transparent}
#fxin .modcol.vrcmod [data-mo="col"]{display:none}
.vrchb .vrcm2{position:relative}.vrchb .vrcm2.has{color:#7fe3b0}.vrchb .vrcm2.on{color:var(--acc,#4cc9f0)}
.vrchb .vrcm2 i{position:absolute;right:-2px;bottom:-2px;font:600 8px/10px var(--ffu,sans-serif);font-style:normal;min-width:10px;height:10px;border-radius:5px;background:#2b6b4c;color:#fff;text-align:center;padding:0 2px}`;document.head.appendChild(st)})();
/* ----- task VRC stage 4 (Ilja, 16 Dec 22:23: "I want the modulators to be inside of the device, like in Bitwig ... a plus
   button on the bottom, and if you press the plus button, you get like an extra row"): the device's modulators now sit
   INSIDE the device frame, in a column of slots between the left rail and the device's picture. Each slot shows the
   modulator's live wave (the same scope the engine already paints), its name and a map arrow (🎯 then click a knob);
   empty slots below show a ＋; when the column is full a new column of ＋ slots opens beside it. Click a slot to open its
   full controls (rate, shape, amount, targets) in an editor column next to the slots; click it again (or ‹) to close.
   Same modulator engine, cards and wiring as before (modWire / modCard / modTick / modPaint): nothing new runs per
   frame, no new timers, canvases only one small scope per modulator. Rail button still shows / hides it.
   Off: UI.mdInOff=true (stage 3 panel outside the device). */
const MDI_ROWS=3,MDI_ARR='<svg viewBox="0 0 20 12" width="18" height="11" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="5" cy="6" r="3.2" fill="currentColor" stroke="none"/><path d="M9 6h9M14.5 2.5 18 6l-3.5 3.5"/></svg>';
function mdiKey(t,fid){return String(t.id)+':'+String(fid)}
function mdiSel(t,fid,L){UI.mdEd=UI.mdEd||{};const id=UI.mdEd[mdiKey(t,fid)];return L.some(m=>m.id===id)?id:null}
function mdIn(t,fid){const L=(t.mods||[]).filter(m=>mdDevOf(t,m)===String(fid)),sel=mdiSel(t,fid,L),key=esc(mdiKey(t,fid));
  const cols=Math.max(1,Math.ceil((L.length+1)/MDI_ROWS)),cells=cols*MDI_ROWS;let h='';
  for(const m of L){const T=MODT[m.type]||{n:'Mod',c:'#4cc9f0',ic:''},n=(m.routes||[]).length;
    h+=`<div class="mcard mslot${m.off?' off':''}${m.id===sel?' on':''}" data-mid="${m.id}" data-mds="${key}" style="--c:${T.c}" title="${esc(mlName(t,m))}${n?' · '+n+' target'+(n>1?'s':''):''}: click to ${m.id===sel?'close':'open'} its controls"><canvas class="mscope"></canvas><b class="msn">${esc(mlName(t,m))}</b><button data-mo="map" class="mmap${MOD.map===m.id?' on':''}" title="Map: then click any knob or slider in the devices to modulate it">${MDI_ARR}</button>${n?`<i class="msk">${n}</i>`:''}</div>`}
  for(let i=L.length;i<cells;i++)h+=`<button class="mslot madd2" data-mdadd="${esc(String(fid))}" title="Add a modulator to this device">＋</button>`;
  let ed='';const m=sel&&L.find(x=>x.id===sel);if(m){const T=MODT[m.type]||{c:'#4cc9f0'};ed=`<div class="mded" style="--c:${T.c}">${modCard(t,m).replace('<div class="mct">','<div class="mct"><button data-mdx="'+key+'" class="mdx" title="Close the controls">‹</button>')}</div>`}
  return`<div class="modcol vrcmod mdin" data-mdf="${esc(String(fid))}" data-d="mods"><div class="mdgrid" style="--mdc:${cols}">${h}</div>${ed}</div>`}
/* a new modulator belongs to the device whose ＋ was clicked, and opens its controls */
function mdiAdd(t,fid,k){pushUndo();t.mods=t.mods||[];const m=modNew(k);m.dev=String(fid);t.mods.push(m);UI.modC=false;UI.mlTab=UI.mlTab||{};UI.mlTab[t.id]=m.id;UI.mdEd=UI.mdEd||{};UI.mdEd[mdiKey(t,fid)]=m.id;saveUI();changed(false);renderFx()}
window.addEventListener('click',e=>{const tg=e.target;if(!tg||!tg.closest||!mdOn())return;
  const a=tg.closest('#fxin [data-mdadd]');if(a){e.stopImmediatePropagation();e.preventDefault();const t=curT();if(!t)return;const fid=a.dataset.mdadd,r=a.getBoundingClientRect();
    const SUB={lfo:'A repeating wave, in time or free',rnd:'Random values: steps, smooth or slow drift',steps:'4 to 16 steps you draw, in time with the song',env:'Opens and closes with the notes on this track',side:'Follows the level of another track (ducking, pumping)',vmap:'Moving particles: up to 8 controls each follow one particle'};
    const items=[{head:'Add a modulator'},...['lfo','rnd','steps','env','side','vmap'].filter(k=>MODT[k]).map(k=>{const T=MODT[k];return{label:T.n,ic:`<svg viewBox="0 0 20 20" fill="none" stroke="${T.c}" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${T.ic}</svg>`,sub:SUB[k],act:()=>mdiAdd(t,fid,k)}})];
    if(!t.macro)items.push('-',{label:'🎛 Macros',sub:'A macro device: your own dials, sliders, XY pads and buttons',act:()=>{pushUndo();t.macro=macNew();MAC.edit=true;changed(false);renderFx();toast('Macro device added. Click 🎯 on a control, then any knob, to map it.')}});
    openMenu(r.right+3,r.top,items);return}
  const x=tg.closest('#fxin [data-mdx]');if(x){e.stopImmediatePropagation();e.preventDefault();UI.mdEd=UI.mdEd||{};delete UI.mdEd[x.dataset.mdx];saveUI();renderFx();return}
  const s=tg.closest('#fxin .mslot[data-mds]');if(s&&!tg.closest('button')){e.stopImmediatePropagation();UI.mdEd=UI.mdEd||{};const k=s.dataset.mds;UI.mdEd[k]=UI.mdEd[k]===s.dataset.mid?null:s.dataset.mid;if(!UI.mdEd[k])delete UI.mdEd[k];saveUI();renderFx()}},true);
/* a press on a slot is a click, not the device chain's drag-to-scroll (which captures the pointer on #fxin) */
window.addEventListener('pointerdown',e=>{const tg=e.target;if(e.button!==0||!tg||!tg.closest||tg.closest('button'))return;if(tg.closest('#fxin .mslot[data-mds]'))e.stopPropagation()},true);
(function(){const st=document.createElement('style');st.id='mdiCss';st.textContent=`
#fxin .dev>.modcol.mdin{flex:none;display:flex;flex-direction:row;align-items:stretch;gap:4px;min-width:0!important;max-width:none!important;width:auto;margin:0;padding:4px 2px 4px 4px;border:0;background:none;border-radius:0}
#fxin .mdin .mdgrid{display:grid;grid-template-rows:repeat(${MDI_ROWS},minmax(0,1fr));grid-auto-flow:column;grid-auto-columns:104px;gap:4px;min-height:0}
#fxin .mdin .mslot{position:relative;min-width:0;min-height:0;margin:0;border-radius:var(--dvri,8px);overflow:hidden}
#fxin .mdin .mcard.mslot{display:block;padding:0;gap:0;cursor:pointer;background:rgba(0,0,0,.34);border:1px solid rgba(255,255,255,.07)}
#fxin .mdin .mcard.mslot:hover{border-color:color-mix(in srgb,var(--c) 45%,transparent)}
#fxin .mdin .mcard.mslot.on{border-color:color-mix(in srgb,var(--c) 85%,transparent);background:color-mix(in srgb,var(--c) 9%,rgba(0,0,0,.34))}
#fxin .mdin .mslot .mscope{position:absolute;left:4px;top:5px;width:calc(100% - 8px);height:calc(100% - 25px);background:none;border-radius:0;pointer-events:none}
#fxin .mdin .mslot .msn{position:absolute;right:6px;top:3px;font:var(--fw6) 9.5px/12px var(--ffu);letter-spacing:.04em;color:#c9ccd6;text-transform:uppercase;pointer-events:none;max-width:80%;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#fxin .mdin .mslot .mmap{position:absolute;left:50%;bottom:2px;transform:translateX(-50%);width:30px;min-height:16px;height:16px;padding:0;display:grid;place-items:center;color:var(--c);background:transparent;border:1px solid transparent;border-radius:5px}
#fxin .mdin .mslot .mmap:hover{background:rgba(255,255,255,.06)}#fxin .mdin .mslot .mmap.on{background:color-mix(in srgb,var(--c) 30%,transparent);border-color:var(--c)}
#fxin .mdin .mslot .msk{position:absolute;right:5px;bottom:3px;font:var(--fw6) 9px/12px var(--ffu);font-style:normal;color:var(--c);pointer-events:none}
#fxin .mdin .mslot.off{opacity:.5}
#fxin .mdin .madd2{display:grid;place-items:center;font-size:20px;line-height:1;color:#7d8292;background:rgba(255,255,255,.025);border:1px solid rgba(255,255,255,.06);padding:0;min-height:0;height:auto;width:auto}
#fxin .mdin .madd2:hover{color:#e8ebf3;background:rgba(255,255,255,.06)}
#fxin .mdin .mded{flex:none;width:330px;display:flex;min-height:0}
#fxin .mdin .mded>.mcard{flex:1;min-width:0;display:grid;grid-template-columns:110px minmax(0,1fr);grid-template-rows:auto minmax(0,1fr) auto;gap:4px 8px;padding:5px 7px;min-height:0;overflow:hidden;border-radius:var(--dvri,8px)}
#fxin .mdin .mded .mct{grid-column:1/3}#fxin .mdin .mded .mscope{grid-column:1;grid-row:2;width:110px;height:100%!important;min-height:40px}
#fxin .mdin .mded .mctl{grid-column:2;grid-row:2;display:flex;flex-direction:column;gap:3px;min-height:0;overflow:hidden}
#fxin .mdin .mded .mroutes{grid-column:1/3;flex-wrap:nowrap;overflow-x:auto;scrollbar-width:none;min-height:20px}
#fxin .mdin .mded .mct .mdx{width:18px;font-size:15px;color:#c9ccd6}
#fxin .mdin .mded .mcard select,#fxin .mdin .mded .mcard .mrow button{min-height:20px;height:20px}
#fxin .mdin .mded .mcard .mlb{width:auto;margin-right:2px}
#fxin .mdin .mded .mstep{height:30px}
#fxin .mdin .mded:has(.vmcard){width:auto}
body.fxmin #fxin .mdin .mslot .mscope{display:none}`;document.head.appendChild(st)})();
/* ===== end task VRC ===== */
