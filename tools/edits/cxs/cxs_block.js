/* ===== task CXS (15 Dec 2026, docs/cortex-plan.md section 3): Cortex's model download store, page side. The real-instrument models
   (NSynth v2: Strings, Brass, Flute, Reed, Voice, each with its performer) are not built into 421Thalamus; the shell
   (desktop/cortex-models.js) downloads one on first use into app storage, checks its SHA-256 and hands its path to the engine
   with the scene. Here: the models join the model menus (group Real instruments, "download" until installed), picking one starts
   its download, a small Instruments box under Model shows size, progress and state, and when a model arrives the song goes to
   the engine again so it plays. No loop, timer or canvas: progress arrives as shell events and only touches its own bar.
   Offline: installed models play, the list comes from the copy the shell kept, a missing one says it waits for the network.
   Off switch: UI.cxsOn=false (no menus entries, no box, no downloads). ===== */
const CXS={st:null,busy:false,prog:new Map(),err:new Map(),tried:new Map(),off:null,v2:null,v2busy:false};
/* the store models are v2 (ddsp-gru128-v2): 421Thalamus plays them from alengine 1.52 (CX-E3), whose 'caps' says cortexV2; before that they
   are refused (silent), so nothing downloads by itself until the engine says so. Asked once each time the engine comes on. */
function cxsV2(){if(UI.crxEng===true)return true;if(!(typeof NBE==='object'&&NBE.on)){CXS.v2=null;return false}if(CXS.v2!==null||CXS.v2busy)return CXS.v2===true;
  const A=nbApi();if(!A||!A.cmd)return false;CXS.v2busy=true;Promise.resolve().then(()=>A.cmd('caps')).then(r=>{CXS.v2=!!(r&&r.ok&&r.cortexV2)}).catch(()=>{CXS.v2=false}).finally(()=>{CXS.v2busy=false;if(CXS.v2){cxsNeed();cxsRedraw()}});return false}
const CXSDEF=[['strings','Strings'],['brass','Brass'],['flute','Flute'],['reed','Reed'],['voice','Voice']];
function cxsApi(){return UI.cxsOn===false?null:(window.audiolabDesktop&&window.audiolabDesktop.cortexModels||window.CXS_FAKE||null)}
function cxsList(){const L=CXS.st&&CXS.st.list;return L&&L.length?L:CXSDEF.map(([id,name])=>({id,name,g:'Real instruments',have:false,size:0}))}
function cxsOf(id){return cxsList().find(m=>m.id===id)||null}
function cxsMerge(){if(UI.cxsOn===false)return;let n=0;for(const m of cxsList())if(!CRXLIST.some(x=>x[0]===m.id)){CRXLIST.push([m.id,m.name,m.g||'Real instruments']);n++}if(n)crxSync()}
function cxsMB(b){return b>0?(b/1e6<.95?Math.max(.1,b/1e6).toFixed(1):(b/1e6).toFixed(1))+' MB':''}
function cxsRedraw(){try{if(document.querySelector('.phid .cxs'))renderFx()}catch(e){}}
function cxsStatus(fresh){const A=cxsApi();if(!A||CXS.busy)return Promise.resolve(CXS.st);CXS.busy=true;cxsBind();
  return Promise.resolve().then(()=>A.status(!!fresh)).then(r=>{if(r&&r.ok){CXS.st=r;cxsMerge()}return CXS.st}).catch(()=>CXS.st).finally(()=>{CXS.busy=false;cxsRedraw()})}
/* progress from the shell: only the bar and the label of that model change */
function cxsBind(){const A=cxsApi();if(!A||CXS.off||typeof A.onProgress!=='function')return;
  CXS.off=A.onProgress(d=>{if(!d||!d.id)return;if(d.err||d.done){CXS.prog.delete(d.id);return}CXS.prog.set(d.id,d);
    const pc=d.total>0?Math.round(100*d.got/d.total):0;for(const el of document.querySelectorAll('.cxs [data-cxsp="'+CSS.escape(d.id)+'"]')){const i=el.querySelector('i'),b=el.querySelector('b');if(i)i.style.width=pc+'%';if(b)b.textContent=pc+' %'}})}
/* first use: a Cortex device that names a store model that is not here downloads it (each model at most once a minute) */
function cxsIds(){const o=new Set();try{for(const t of S.tracks){if(t.inst&&t.inst.preset==='cortex')for(const k of['ma','mb','mc','md'])o.add(t.inst[k]);
  for(const f of t.fx||[])if(f&&f.type==='cortex'){const p=f.p||f;for(const k of['ma','mb','mc','md'])o.add(p[k])}}}catch(e){}return o}
function cxsNeed(){const A=cxsApi();if(!A||!cxsV2())return;if(!CXS.st){if(!CXS.busy&&[...cxsIds()].some(id=>CXSDEF.some(d=>d[0]===id)))cxsStatus(false).then(cxsNeed);return}
  const now=performance.now();for(const id of cxsIds()){const m=cxsOf(id);if(!m||m.have||m.busy||CXS.prog.has(id))continue;if(now-(CXS.tried.get(id)||-1e9)<60000)continue;CXS.tried.set(id,now);cxsGet(id)}}
function cxsGet(id){const A=cxsApi();if(!A)return Promise.resolve(null);const m=cxsOf(id);if(m)m.busy=true;CXS.err.delete(id);CXS.prog.set(id,{id,got:0,total:m&&m.size||0});cxsBind();cxsRedraw();
  return Promise.resolve().then(()=>A.get(id)).then(r=>{CXS.prog.delete(id);
    if(r&&r.ok){toast('Cortex: '+(m?m.name:id)+' is ready.');return cxsStatus(false).then(()=>{try{if(typeof NBE==='object'&&NBE.on&&NBE.ready)nbSend(true)}catch(e){}})}
    const msg=(r&&r.err)||'no answer';CXS.err.set(id,msg);if(m)m.busy=false;toast('Cortex could not download '+(m?m.name:id)+': '+msg+'.')})
    .catch(e=>{CXS.prog.delete(id);CXS.err.set(id,String(e&&e.message||e));if(m)m.busy=false}).finally(cxsRedraw)}
function cxsRemove(id){const A=cxsApi();if(!A)return;Promise.resolve().then(()=>A.remove(id)).then(()=>cxsStatus(false))}
/* the Instruments box (Sound tab, under Model) */
function cxsBox(){const A=cxsApi(),st=CXS.st,L=cxsList();
  let rows='';for(const m of L){const p=CXS.prog.get(m.id),er=CXS.err.get(m.id);let r;
    if(p){const pc=p.total>0?Math.round(100*p.got/p.total):0;r='<span class="cxsbar" data-cxsp="'+esc(m.id)+'"><i style="width:'+pc+'%"></i><b>'+pc+' %</b></span>'}
    else if(m.have)r=(m.update?'<button type="button" data-cxs-get="'+esc(m.id)+'" title="A newer version of this model is in the store">Update</button>':'<span class="cxsok" title="Downloaded: plays without the internet">✓</span>')+'<button type="button" class="cxsrm" data-cxs-rm="'+esc(m.id)+'" title="Remove the download (projects keep the choice; it downloads again when used)">×</button>';
    else r=A?'<button type="button" data-cxs-get="'+esc(m.id)+'" title="'+esc(er?'Last try: '+er:'Download now (it also downloads by itself when a Model menu picks it)')+'">'+(er?'Retry':'Get')+'</button>':'';
    rows+='<div class="cxsr" title="'+esc(m.note||'')+'"><span class="cxsn">'+esc(m.name)+'</span><span class="cxss">'+esc(cxsMB(m.size))+'</span><span class="cxsx">'+r+'</span></div>'}
  const foot=!A?'Download these in the desktop app.':!cxsV2()?'These play from 421Thalamus 1.52 on; until then they only download when you press Get.':st&&!st.online&&L.some(m=>!m.have)?'Offline: downloads start when you are online again.':'Trained on NSynth notes (Google Magenta), CC BY 4.0.';
  return'<section class="phis cxs" data-ps="Instruments"><span class="phih">Real instruments</span><div class="cxsl">'+rows+'</div><div class="cxsf">'+esc(foot)+'</div></section>'}
{const _p=phiPanel;phiPanel=function(r,t,I){const h=_p.apply(this,arguments);if(!r||r.type!=='cortex'||UI.cxsOn===false)return h;
  if(!CXS.st&&!CXS.busy&&cxsApi())queueMicrotask(()=>cxsStatus(false));
  const i=h.indexOf('<section class="phis" data-ps="Model">');if(i<0)return h;const j=h.indexOf('</section>',i);if(j<0)return h;
  return h.slice(0,j+10)+cxsBox()+h.slice(j+10)}}
/* model menus: a store model that is not downloaded says so */
{const _s=phiSel;phiSel=function(r,I,k){const h=_s.apply(this,arguments);if(!r||r.type!=='cortex'||!/^m[abcd]$/.test(k)||UI.cxsOn===false)return h;let o=h;
  for(const m of cxsList())if(!m.have)o=o.replace('<option value="'+esc(m.id)+'"',x=>x+' data-cxs="1"').replace(new RegExp('(<option value="'+m.id+'"[^>]*>)'+esc(m.name).replace(/[.*+?^${}()|[\]\\]/g,'\\$&')+'</option>'),'$1'+esc(m.name)+' (download'+(m.size?', '+cxsMB(m.size):'')+')</option>');
  return o}}
/* the engine's model list replaces CRXLIST: the store models stay in it */
{const _m=CRX_HOOKS.setModels;CRX_HOOKS.setModels=function(){const r=_m.apply(this,arguments);cxsMerge();return r}}
CRX_HOOKS.store2=CXS;CRX_HOOKS.need=cxsNeed;
/* a pick in a Model menu, and every song sent to the engine, checks for models to download */
document.addEventListener('change',e=>{const s=e.target&&e.target.closest&&e.target.closest('.phid select[data-phs]');if(s&&/^m[abcd]$/.test(s.dataset.phs))queueMicrotask(cxsNeed)});
document.addEventListener('click',e=>{const b=e.target&&e.target.closest&&e.target.closest('.cxs [data-cxs-get],.cxs [data-cxs-rm]');if(!b)return;e.preventDefault();e.stopPropagation();
  if(b.dataset.cxsGet)cxsGet(b.dataset.cxsGet);else cxsRemove(b.dataset.cxsRm)},true);
{const _s=nbSend;nbSend=function(){try{cxsNeed()}catch(e){}return _s.apply(this,arguments)}}
document.head.insertAdjacentHTML('beforeend','<style id="cxsCss">.phid .cxs .cxsl{display:grid;gap:2px;min-width:150px}.phid .cxs .cxsr{display:grid;grid-template-columns:1fr auto 74px;align-items:center;gap:6px;font-size:10.5px;height:20px}'
  +'.phid .cxs .cxss{opacity:.55;font-size:9.5px}.phid .cxs .cxsx{display:flex;justify-content:flex-end;align-items:center;gap:4px}.phid .cxs button{height:18px;min-height:18px;font-size:10px;padding:0 7px;margin:0}.phid .cxs .cxsrm{padding:0 5px;opacity:.6}.phid .cxs .cxsok{color:#7fd99a;padding:0 4px}'
  +'.phid .cxs .cxsbar{position:relative;height:12px;border-radius:6px;background:color-mix(in srgb,currentColor 12%,transparent);overflow:hidden;flex:1}.phid .cxs .cxsbar i{position:absolute;inset:0 auto 0 0;background:#ff7ab6;opacity:.75}'
  +'.phid .cxs .cxsbar b{position:relative;display:block;text-align:center;font-size:9px;line-height:12px;font-weight:600}.phid .cxs .cxsf{font-size:9px;opacity:.55;margin-top:3px;max-width:220px;white-space:normal}</style>');
cxsMerge();
/* ===== end task CXS ===== */
