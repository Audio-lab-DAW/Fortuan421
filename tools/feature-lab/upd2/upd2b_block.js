/* ===== task UPD2 b (Ilja, 11 Dec 2026): the manual Updates window (Check for updates) in the newer style. One logo (the rings mark, whole), Installed / Newest / Last checked
   as three boxes, "UI" instead of "Page (index.html)", three or four very short change points, the sizes quietly below, the light engine on the window, and
   "Revert to older version" (a quiet button) that opens a list of older versions with a short change point each. Only the kept previous app can be installed
   from that list (a page older than its app cannot run); the other rows show what each version changed. Edit script tools/feature-lab/upd2/upd2b_edit.py. ===== */
const UPDV2={rev:false,lsp:false};
function updv2Short(t){t=String(t||'').trim().split(/(?<=[.!?])\s/)[0].replace(/\.$/,'');return t.length>64?t.slice(0,62).replace(/\s+\S*$/,'')+'…':t}
function updv2Mb(b){b=+b;return b>=1048576?(b>=1e8?Math.round(b/1048576):(b/1048576).toFixed(1))+' MB':''}
function updv2(){const d=document.getElementById('updDlg');if(!d)return;const w=d.querySelector('.updw');if(!w)return;w.classList.add('updv2');
  if(!UPDV2.lsp&&window.LSP_HOOKS&&LSP_HOOKS.room){UPDV2.lsp=true;try{LSP_HOOKS.material('#updDlg .updw','matte');LSP_HOOKS.room({sel:'#updDlg .updw',lit:'button.pri'})}catch(e){}}
  const h=d.querySelector('.updh');
  if(h){h.querySelectorAll('.cdi,.uywlogo,.nbftm,.nbftw').forEach(x=>x.remove());
    let cv=h.querySelector('canvas.scA0');if(!cv){cv=document.createElement('canvas');cv.className='scA0';cv.dataset.px='44';cv.setAttribute('aria-hidden','true');h.insertBefore(cv,h.querySelector('.updx'));try{scFgPaint(h)}catch(e){}}
    const b=h.querySelector('b'),s=h.querySelector('.updsub');if(b)b.textContent='Updates';if(s)s.textContent='Checked at start and every hour.'}
  const rev=UPDV2.rev;
  for(const q of['.updg','.upds','.nbup','.updn','.updsz'])d.querySelectorAll(q).forEach(x=>{x.style.display=rev?'none':''});
  let rp=d.querySelector('.updrev');
  if(rev){const N=(UPD.notes||[]),inst=updV((UPD.r&&UPD.r.installed)||VERSION),pv=typeof NBU!=='undefined'&&NBU.r&&NBU.r.previous&&NBU.r.previous.path?NBU.r.previous:null;
    const L=N.filter(n=>updCmp(n.v,inst)<0).slice(0,15);
    const html='<h5>Revert to an older version</h5><p>Your songs and settings stay.</p>'
      +(pv?'<div class="updrow pv"><span><b>Previous app</b>'+(pv.engine?' · engine '+esc(String(pv.engine).replace(/^alengine\b/i,'421Thalamus')):'')+'<small>The app you had before the last full update, kept next to this one.</small></span><button data-up="nbback" class="pri">Revert</button></div>':'<p class="updnote">No earlier app is kept on this computer yet. After the next full update, the app you have now is kept here.</p>')
      +'<h5>Earlier versions</h5><ul class="updrl">'+(L.length?L.map(x=>'<li><b>'+esc(x.v)+'</b><span>'+esc(updv2Short(x.t))+'</span></li>').join(''):'<li><span>The list is not loaded yet.</span></li>')+'</ul>';
    if(!rp){rp=document.createElement('div');rp.className='updrev';w.insertBefore(rp,w.querySelector('.cdb'))}
    if(rp.dataset.h!==html){rp.dataset.h=html;rp.innerHTML=html}
    d.querySelector('.cdb').innerHTML='<button data-up="revback">Back</button>';return}
  if(rp)rp.remove();
  const g=d.querySelector('.updg');if(g&&g.children[3])g.children[3].remove();
  const pk=d.querySelector('.nbupk');if(pk){if(pk.classList.contains('full'))pk.textContent='Full update available: new engine, app and UI. The app restarts itself.';else if(pk.classList.contains('page'))pk.textContent='UI update available. No new engine.'}
  d.querySelectorAll('.nbup th,.nbup td').forEach(c=>{if(/^Page \(index\.html\)$/.test(c.textContent))c.textContent='UI'});
  d.querySelectorAll('.nbup small:not(.nbuist)').forEach(x=>x.remove());
  const sp=d.querySelector('.upds>span:last-child');if(sp&&/Full update:/.test(sp.textContent))sp.textContent=sp.textContent.replace(/\bpage\b/g,'UI').replace(/\. Or only the UI/,'. Or only the UI');
  const li=d.querySelectorAll('.updn li');li.forEach((x,i)=>{if(i>3){x.remove();return}const b=x.querySelector('b');if(b){const t=x.textContent.slice(b.textContent.length).trim();x.innerHTML='<b>'+esc(b.textContent)+'</b> '+esc(updv2Short(t))}});
  const r=UPD.r||{},nb=typeof NBU!=='undefined'&&NBU.r,o=nb&&nb.offered,full=nb&&nb.decision&&nb.decision.kind==='full';
  const up=full&&o&&o.size?o.size:r.size,ap=nb&&nb.appSize;
  let z=d.querySelector('.updsz');const txt=(ap?'App '+updv2Mb(ap):'')+(ap&&up?' · ':'')+(up?'This update '+updv2Mb(up):'');
  if(txt){if(!z){z=document.createElement('div');z.className='updsz';d.querySelector('.updw').insertBefore(z,d.querySelector('.cdb'))}z.textContent=txt}else if(z)z.remove();
  const cb=d.querySelector('.cdb');if(cb&&!UPD.busy&&!(typeof NBU!=='undefined'&&NBU.ist)){cb.querySelectorAll('[data-up="nbback"]').forEach(x=>x.remove());
    if(window.audiolabDesktop&&!cb.querySelector('[data-up="rev"]'))cb.insertAdjacentHTML('afterbegin','<button data-up="rev" class="updrevb" title="Go back to an earlier version">Revert to older version</button>')}}
try{const _upV2=updPaint;updPaint=function(){const ret=_upV2.apply(this,arguments);try{updv2()}catch(e){console.error('Updates window',e)}return ret}}catch(e){}
try{const _uaV2=updAct;updAct=async function(k){if(k==='rev'){UPDV2.rev=true;updPaint();return}if(k==='revback'){UPDV2.rev=false;updPaint();return}if(k==='x')UPDV2.rev=false;return _uaV2.apply(this,arguments)}}catch(e){}
{const st=document.createElement('style');st.textContent='.updv2 .updg{grid-template-columns:repeat(3,1fr)}.updv2 .updh{align-items:flex-start}.updv2 .updh canvas.scA0{margin:0 4px 0 0;order:2}.updv2 .updh .updx{order:3}'
 +'.updsz{font-size:var(--fs1);color:#7f8491;margin:-2px 2px 0}.updrevb{background:none!important;border-color:transparent!important;box-shadow:none!important;color:#9ba0ad!important;margin-right:auto}.updrevb:hover{color:#e6e8ee!important;text-decoration:underline}'
 +'.updrev h5{margin:0 0 6px;font:var(--fw6) var(--fs1)/13px var(--ffu);color:#9a9da9}.updrev p{margin:0 0 10px;font-size:var(--fs2);color:#c9ccd6}.updrev .updnote{color:#9ba0ad}.updrow{display:flex;align-items:center;gap:10px;padding:10px 12px;border-radius:10px;background:rgba(6,7,10,.6);border:1px solid rgba(255,255,255,.1);margin-bottom:12px}.updrow span{flex:1;min-width:0;font-size:var(--fs2)}.updrow small{display:block;color:#8b8f9c;font-size:var(--fs1)}'
 +'.updrl{margin:0;padding:0;list-style:none;display:grid;gap:5px;max-height:250px;overflow:auto}.updrl li{display:flex;gap:10px;font-size:var(--fs2);line-height:1.4;color:#c9ccd6}.updrl li b{flex:none;min-width:42px;font:var(--fw6) var(--fs1)/18px var(--ffu);color:#7be0b0}';document.head.appendChild(st)}
