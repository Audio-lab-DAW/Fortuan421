/* ===== task CX-U3 (16 Dec 2026, docs/cortex-plan.md section 7): the Train page of Cortex. Pick .wav recordings of one instrument (Add or
   drop), a name, minutes and what it is most like; first use downloads the Train helper (desktop/cortex-train.js, task CX-L3); Train starts
   one job, progress arrives as shell events and only touches this page's own bar and line; Listen now plays the newest snapshot
   (a new file per version, so the engine loads it fresh); a finished model goes to the model menus under Mine and is saved inside the
   project (S.crxModels[id].b64 / .p64), so the project reopens with it on another computer (the shell writes it once per session).
   Ilja's rule: nothing trains while the song plays: the helper pauses on Play and resumes on Stop (it listens to the transport's song-clock
   messages; no observer, timer, loop or canvas). Off switch: UI.cxtOn=false (the disabled CX-U1 shell stays). ===== */
const CXT={st:null,off:null,job:null,last:null,dl:null,snap:0,files:[],name:'',min:10,like:'talk',err:'',id:'',watch:false,paused:false,put:new Set(),busy:false};
const CXTLIKE=[['talk','A voice (sung, hummed, spoken)'],['drone','Bowed or held notes'],['swell','Slow swells and pads'],['beam','Bright, zappy leads'],['saw','Brass, reed, saw-like'],['psyb','A bass']];
function cxtApi(){return UI.cxtOn===false?null:(window.audiolabDesktop&&window.audiolabDesktop.cortexTrain||window.CXT_FAKE||null)}
function cxtSlug(s){return String(s||'').toLowerCase().replace(/[^a-z0-9]+/g,'-').replace(/^-+|-+$/g,'').slice(0,20)||'model'}
function cxtB64(u){u=u instanceof Uint8Array?u:new Uint8Array(u||[]);let s='';for(let i=0;i<u.length;i+=32768)s+=String.fromCharCode.apply(null,u.subarray(i,i+32768));return btoa(s)}
function cxtBytes(b){const s=atob(b||''),u=new Uint8Array(s.length);for(let i=0;i<s.length;i++)u[i]=s.charCodeAt(i);return u}
function cxtRedraw(){try{if(document.querySelector('.phid .crxtr'))renderFx()}catch(e){}}
function cxtStatus(){const A=cxtApi();if(!A||CXT.busy)return Promise.resolve(CXT.st);CXT.busy=true;cxtBind();
  return Promise.resolve().then(()=>A.status()).then(r=>{if(r&&r.ok){CXT.st=r;if(r.running&&!CXT.job){CXT.job=r.running.id;CXT.last=r.running.last;cxtWatch(true)}}return CXT.st}).catch(()=>CXT.st).finally(()=>{CXT.busy=false;cxtRedraw()})}
/* the line and the bar: written in place, never a re-render per message */
function cxtLine(){const d=CXT.last||{};if(CXT.dl)return'Downloading the Train helper… '+(CXT.dl.total>0?Math.round(100*CXT.dl.got/CXT.dl.total)+' %':'');
  if(CXT.err)return CXT.err;if(!CXT.job)return CXT.st&&CXT.st.have?'Ready. Training runs in the background and pauses while the song plays.':'The first Train downloads the Train helper (about 200 MB, once).';
  if(CXT.paused)return'Paused while the song plays. It goes on when you press Stop.';
  if(d.t==='label')return'Listening to the recordings… '+d.i+' of '+d.n;if(d.t==='start')return'Starting ('+(d.device==='mps'?'the Mac\'s GPU':'the processor')+')…';
  if(d.t==='progress'||d.t==='snapshot'){const p=CXT.lastP||d;return'Training: step '+p.step+' · '+(p.sec_per_step||0).toFixed(2)+' s a step · about '+Math.ceil((p.eta_s||0)/60)+' min left'}
  if(d.t==='done')return'Finishing the performer…';return'Training…'}
function cxtPct(){if(CXT.dl)return CXT.dl.total>0?100*CXT.dl.got/CXT.dl.total:0;const p=CXT.lastP;if(!CXT.job||!p)return 0;const tot=CXT.min*60;return Math.max(2,Math.min(99,100*(1-(p.eta_s||0)/tot)))}
function cxtPaint(){for(const el of document.querySelectorAll('.phid .crxtr [data-cxt="line"]'))el.textContent=cxtLine();for(const el of document.querySelectorAll('.phid .crxtr .crxpb>i'))el.style.width=cxtPct().toFixed(1)+'%';
  for(const el of document.querySelectorAll('.phid .crxtr [data-cxt="listen"]'))el.disabled=!CXT.snap}
function cxtBind(){const A=cxtApi();if(!A||CXT.off||typeof A.onProgress!=='function')return;
  CXT.off=A.onProgress(d=>{if(!d)return;if(d.t==='download'){CXT.dl=d.done?null:d;cxtPaint();return}if(CXT.job&&d.job&&d.job!==CXT.job)return;
    if(d.t==='progress')CXT.lastP=d;if(d.t==='snapshot')CXT.snap++;if(d.t==='paused')CXT.paused=true;if(d.t==='resumed')CXT.paused=false;
    if(d.t==='error'){CXT.err='Training stopped: '+(d.msg||'error');}
    if(d.t==='done'&&d.path)cxtFinish(d.job||CXT.job);
    if(d.t==='exit'){const was=CXT.job;CXT.job=null;CXT.paused=false;cxtWatch(false);if(d.code&&!CXT.err)CXT.err='The Train helper stopped ('+d.code+').';if(was)cxtRedraw();return}
    CXT.last=d;cxtPaint()})}
/* Ilja's rule: pause while playing. The transport already tells the song clock 'go' and 'stop' (sclk); this listens there, so no
   observer or timer is added. Only acts while a job runs. */
function cxtWatch(on){CXT.watch=!!on;if(on)cxtPlay(cxtPlaying())}
function cxtPlay(pl){const A=cxtApi();if(!CXT.watch||!A||!CXT.job)return;if(pl&&!CXT.paused){CXT.paused=true;A.pause()}else if(!pl&&CXT.paused){CXT.paused=false;A.resume()}cxtPaint()}
{const _c=sclk;sclk=function(m){const r=_c.apply(this,arguments);if(m==='go'||m==='stop')try{cxtPlay(m==='go')}catch(e){}return r}}
function cxtPlaying(){const b=document.getElementById('bPlay');return!!(b&&b.classList.contains('on'))}
/* the trained model as a project model: menus under Mine, bytes inside the project */
function cxtUse(id){const t=typeof curT==='function'?curT():null;if(!t||!t.inst||t.inst.preset!=='cortex')return;t.inst.ma=id;crxSync();try{renderFx()}catch(e){}try{if(typeof NBE==='object'&&NBE.on&&NBE.ready)nbSend(true)}catch(e){}}
function cxtListen(){const A=cxtApi();if(!A||!CXT.job||!CXT.snap)return;const id=CXT.id;
  Promise.resolve().then(()=>A.keep(CXT.job,'snapshot',id)).then(r=>{if(!r||!r.ok){toast('Cortex: the snapshot could not be loaded ('+(r&&r.err||'no answer')+').');return}
    CRX_HOOKS.store(id,{name:(CXT.name||'My model')+' (training)',g:'Mine'});cxtUse(id);toast('Cortex: playing the newest snapshot of '+(CXT.name||'My model')+'.')})}
function cxtFinish(job){const A=cxtApi(),id=CXT.id,name=CXT.name||'My model';if(!A||!job)return;
  Promise.resolve().then(()=>A.keep(job,'model',id)).then(async r=>{if(!r||!r.ok){CXT.err='The model could not be kept: '+(r&&r.err||'no answer');cxtPaint();return}
    let b64='',p64='';try{b64=cxtB64(await A.read(job,'model'))}catch(e){}try{p64=cxtB64(await A.read(job,'model.perf'))}catch(e){}
    CRX_HOOKS.store(id,{name,g:'Mine',b64,p64,at:Date.now()});CXT.put.add(id);cxtUse(id);CXT.snap=0;CXT.err='';
    toast('Cortex: '+name+' is trained. It is under Mine in the model menus and saved with the project.')})}
function cxtStart(){const A=cxtApi();if(!A)return;CXT.err='';
  if(!CXT.files.length){CXT.err='Add at least one .wav recording first.';cxtPaint();return}
  const go=()=>Promise.resolve().then(()=>A.start({files:CXT.files.map(f=>f.p),name:CXT.name||'My model',minutes:CXT.min,like:CXT.like})).then(r=>{
    if(!r||!r.ok){CXT.err=(r&&r.err)||'the job did not start';cxtRedraw();return}CXT.job=r.id;CXT.snap=0;CXT.lastP=null;CXT.last={t:'start'};CXT.paused=false;
    CXT.id='mine-'+cxtSlug(CXT.name)+'-'+String(r.id).replace(/[^a-z0-9]/gi,'').toLowerCase().slice(-8);cxtWatch(true);cxtRedraw()});
  if(CXT.st&&CXT.st.have)return go();CXT.dl={got:0,total:0};cxtPaint();
  return Promise.resolve().then(()=>A.download()).then(r=>{CXT.dl=null;if(!r||!r.ok){CXT.err='The Train helper could not be downloaded: '+(r&&r.err||'no answer');cxtRedraw();return}return cxtStatus().then(go)})}
function cxtStop(){const A=cxtApi();if(A&&CXT.job)A.stop()}
function cxtAdd(list){const P=window.audiolabDesktop&&window.audiolabDesktop.files&&window.audiolabDesktop.files.pathOf;let n=0,bad=0;
  for(const f of list||[]){const p=f.cxtPath||(P?P(f):'');if(!/\.wav$/i.test(f.name||p)||!p){bad++;continue}if(!CXT.files.some(x=>x.p===p)){CXT.files.push({p,n:f.name||p.split(/[\\/]/).pop()});n++}}
  if(bad)toast('Cortex trains from .wav files (other files were left out).');if(n&&!CXT.name){const b=CXT.files[0].n.replace(/\.wav$/i,'');CXT.name=b.slice(0,40)}cxtRedraw()}
/* the page */
function cxtPage(){const A=cxtApi(),run=!!CXT.job,st=CXT.st;
  if(!A)return'<section class="phis crxtr" data-ps="Train"><span class="phih">Train your own model</span><div class="crxtb"><div class="crxst">Training runs in the desktop app (Fortuan for Mac or Windows).</div></div></section>';
  const fl=CXT.files.map((f,i)=>'<span class="cxtf" title="'+esc(f.p)+'">'+esc(f.n)+(run?'':'<button type="button" data-cxt-rm="'+i+'" title="Leave this recording out">×</button>')+'</span>').join('');
  const mins=[5,10,20,30,60].map(m=>'<option value="'+m+'"'+(+CXT.min===m?' selected':'')+'>'+m+' min</option>').join('');
  const lk=CXTLIKE.map(([v,n])=>'<option value="'+v+'"'+(CXT.like===v?' selected':'')+'>'+esc(n)+'</option>').join('');
  return'<section class="phis crxtr" data-ps="Train"><span class="phih">Train your own model</span><div class="crxtb">'
    +'<div class="crxdz" data-cxt="drop">'+(fl?'<div class="cxtfl">'+fl+'</div>':'Drop .wav recordings of one instrument here (5 to 15 minutes in all), or')+(run?'':' <button type="button" data-cxt="add">Add recordings…</button>')+'</div>'
    +'<div class="crxrw"><input type="text" data-cxt="name" maxlength="40" placeholder="Name" value="'+esc(CXT.name)+'"'+(run?' disabled':'')+' aria-label="Model name"><select data-cxt="min" aria-label="Training time"'+(run?' disabled':'')+'>'+mins+'</select></div>'
    +'<div class="crxrw"><select data-cxt="like" aria-label="Most like"'+(run?' disabled':'')+' title="Start from the starter sound closest to your recordings">'+lk+'</select>'
    +(run?'<button type="button" data-cxt="stop">Stop</button>':'<button type="button" class="cxtgo" data-cxt="train">'+(st&&st.have?'Train':'Get helper and train')+'</button>')
    +'<button type="button" data-cxt="listen"'+(CXT.snap?'':' disabled')+' title="Play the newest snapshot on this device while it trains">Listen now</button></div>'
    +'<div class="crxpb"><i style="width:'+cxtPct().toFixed(1)+'%"></i></div><div class="crxst" data-cxt="line">'+esc(cxtLine())+'</div></div></section>'}
{const _p=phiPanel;phiPanel=function(r,t,I){const h=_p.apply(this,arguments);if(!r||r.type!=='cortex'||!cxtApi())return h;
  if(!CXT.st&&!CXT.busy)queueMicrotask(cxtStatus);
  return h.replace(/<section class="phis crxtr" data-ps="Train">[\s\S]*?<\/section>/,()=>cxtPage())}}
/* a project that carries trained models: the shell gets their files once per session, then the song goes to the engine again */
function cxtPutAll(){const A=cxtApi(),M=S&&S.crxModels;if(!A||!M||typeof A.put!=='function')return;
  for(const id in M){const m=M[id];if(!/^mine-/.test(id)||!m||!m.b64||CXT.put.has(id))continue;CXT.put.add(id);
    Promise.resolve().then(()=>A.put(id,cxtBytes(m.b64),m.p64?cxtBytes(m.p64):null)).then(r=>{if(r&&r.ok&&!r.have){try{if(typeof NBE==='object'&&NBE.on&&NBE.ready)nbSend(true)}catch(e){}}}).catch(()=>CXT.put.delete(id))}}
{const _s=nbSend;nbSend=function(){try{cxtPutAll()}catch(e){}return _s.apply(this,arguments)}}
CRX_HOOKS.train=CXT;
/* input: clicks, the fields, drops (capture, scoped to the Train page) */
document.addEventListener('click',e=>{const b=e.target&&e.target.closest&&e.target.closest('.phid .crxtr [data-cxt],.phid .crxtr [data-cxt-rm]');if(!b||b.tagName!=='BUTTON')return;e.preventDefault();e.stopPropagation();
  if(b.dataset.cxtRm!=null){CXT.files.splice(+b.dataset.cxtRm,1);cxtRedraw();return}
  const k=b.dataset.cxt;if(k==='add'){const i=document.createElement('input');i.type='file';i.accept='.wav,audio/wav';i.multiple=true;i.onchange=()=>cxtAdd([...i.files]);i.click()}
  else if(k==='train')cxtStart();else if(k==='stop')cxtStop();else if(k==='listen')cxtListen()},true);
document.addEventListener('change',e=>{const s=e.target&&e.target.closest&&e.target.closest('.phid .crxtr [data-cxt]');if(!s)return;e.stopPropagation();const k=s.dataset.cxt;
  if(k==='min')CXT.min=+s.value||10;else if(k==='like')CXT.like=s.value;else if(k==='name')CXT.name=s.value.slice(0,40)},true);
document.addEventListener('input',e=>{const s=e.target&&e.target.closest&&e.target.closest('.phid .crxtr [data-cxt="name"]');if(s){e.stopPropagation();CXT.name=s.value.slice(0,40)}},true);
document.addEventListener('keydown',e=>{if(e.target&&e.target.closest&&e.target.closest('.phid .crxtr input'))e.stopPropagation()},true);
document.addEventListener('dragover',e=>{if(e.target&&e.target.closest&&e.target.closest('.phid .crxtr [data-cxt="drop"]')){e.preventDefault();e.stopPropagation()}},true);
document.addEventListener('drop',e=>{const z=e.target&&e.target.closest&&e.target.closest('.phid .crxtr [data-cxt="drop"]');if(!z||CXT.job)return;e.preventDefault();e.stopPropagation();cxtAdd([...(e.dataTransfer&&e.dataTransfer.files||[])])},true);
document.head.insertAdjacentHTML('beforeend','<style id="cxtCss">.phid .crxtr .crxdz{padding:8px 10px}.phid .crxtr .crxdz button{height:20px;min-height:20px;font-size:10.5px;padding:0 8px;margin:0 0 0 4px}'
  +'.phid .crxtr .cxtfl{display:flex;flex-wrap:wrap;gap:4px;justify-content:center;margin-bottom:4px}.phid .crxtr .cxtf{font-size:10px;padding:1px 4px 1px 7px;border-radius:9px;background:color-mix(in srgb,currentColor 10%,transparent);display:inline-flex;align-items:center;gap:3px;max-width:180px;overflow:hidden;white-space:nowrap}'
  +'.phid .crxtr .cxtf button{height:14px;min-height:14px;padding:0 4px;margin:0;font-size:10px;opacity:.6}.phid .crxtr .crxrw input{height:20px;font-size:11px;flex:1;min-width:0}'
  +'.phid .crxtr .crxrw button{opacity:1}.phid .crxtr .crxrw button:disabled{opacity:.4}.phid .crxtr .crxrw .cxtgo{color:#ffb3d9;border-color:color-mix(in srgb,#ff7ab6 60%,transparent)}.phid .crxtr .crxpb>i{background:#ff7ab6}</style>');
/* ===== end task CX-U3 ===== */
