/* ===== task UPV (Ilja, 13 Dec 2026, 22:44 Brussels: "every time you press update, you actually have the newest version" and "short points,
   what's new related to your previous version"). What happened: at start the app offered the gated UI update 1.316 ("New update available"),
   Update now reloaded into 1.316, and seconds later the Updates window offered the full app 1.352. Two updates in a row; the first was not the newest.
   Now: (1) a UI update is offered only when no full app update brings the same or a newer UI; otherwise the full one is shown right away.
   (2) A full update remembers what it should end on; after the restart the app reads its own app and UI version and says plainly either
   "Fortuan is now version X" with a few short points, or "The update to X did not apply, you are still on Y" with the reason and Try again.
   (3) What's new = short points from desktop/update-notes.txt on main plus the release commit titles "(v1.351)", from your version to the new one
   (the old reader only knew titles starting with "v1.xxx:", so the list was empty). (4) Sizes in exact megabytes with two decimals.
   No loop, no timer apart from one check 3.5 s after start; network only when an update window opens. Edit script tools/feature-lab/upv/upv_edit.py. ===== */
const UPV={notes:null,job:null,tried:false};
const UPV_NOTES='https://raw.githubusercontent.com/Audio-lab-DAW/Fortuan421/main/desktop/update-notes.txt';
function upvShort(t){let s=String(t||'').trim().replace(/^task [A-Za-z0-9 ]+?\s*:\s*/,'').replace(/^\(task [^)]*\)\s*:?\s*/i,'').replace(/\s*\(#\d+\)\s*$/,'').replace(/\s*\(v\d+\.\d+\)/g,'').replace(/^v\d+\.\d+\s*:?\s*/,'').replace(/\s*\(task [^)]*\)/gi,'');
  /* whole sentences, never cut (Ilja 14 Dec: "the whole sentence should be finished") */
  s=s.replace(/\s+/g,' ').replace(/\.$/,'');return s}
async function upvTxt(url,ms){const ac=new AbortController(),tm=setTimeout(()=>ac.abort(),ms||8000);try{const r=await fetch(url,{cache:'no-store',signal:ac.signal});if(!r.ok)throw new Error('HTTP '+r.status);return await r.text()}finally{clearTimeout(tm)}}
function upvLoad(){if(UPV.notes)return Promise.resolve(UPV.notes);if(UPV.job)return UPV.job;UPV.tried=true;
  UPV.job=(async()=>{const m=new Map(),cu=UPDU.com.replace(/per_page=\d+/,'per_page=100');
    const [t,L]=await Promise.all([upvTxt(UPV_NOTES).catch(()=>''),(typeof rnGetAny==='function'?rnGetAny(cu,'',10000):updGet(cu,10000)).catch(()=>[])]);
    for(const line of String(t).split(/\n+/)){const x=/^v(\d+\.\d+)\s*:?\s+(.+)/.exec(line.trim());if(x&&!m.has(x[1]))m.set(x[1],x[2])}
    for(const c of Array.isArray(L)?L:[]){const s=((c&&c.commit&&c.commit.message)||'').split('\n')[0],v=(/\(v(\d+\.\d+)\)/.exec(s)||/^v(\d+\.\d+)\b/.exec(s)||[])[1];if(v&&!m.has(v))m.set(v,s)}
    const out=[...m].map(([v,x])=>({v,t:upvShort(x)})).filter(x=>x.t).sort((a,b)=>updCmp(b.v,a.v));
    if(out.length)UPV.notes=out;UPV.job=null;return out})();return UPV.job}
/* the changes after 'from' up to 'to', newest first, at most 'max' short points */
function upvList(from,to,max){const N=UPV.notes||UPD.notes||[],L=N.filter(n=>n&&n.v&&updCmp(n.v,from)>0&&(!to||updCmp(n.v,to)<=0));return{items:L.slice(0,max||999),more:Math.max(0,L.length-(max||999)),all:L.length}}
function upvUl(S,cls){return`<ul class="${cls||'upvl'}">${S.items.map(x=>`<li>${esc(upvShort(x.t))}</li>`).join('')}${S.more?`<li class="upvm">and ${S.more} more change${S.more>1?'s':''}</li>`:''}</ul>`}
function upvMb(b){b=+b||0;return b>0?(b/1e6).toFixed(2)+' MB':''}
/* the release list everybody reads (Updates window, Revert list, update windows) gets the new reader */
try{const _unU=updNotes;updNotes=async function(){if(UPV.notes)return UPD.notes=UPV.notes;let L=[];try{L=await upvLoad()}catch(e){}if(L&&L.length){UPD.notes=L;return L}return _unU.apply(this,arguments)}}catch(e){}
/* exact megabytes (decimal MB, as Finder shows them), two decimals */
try{updv2Mb=upvMb}catch(e){}
/* (1) a UI update waits for the full app update when that one brings the same or a newer UI */
async function upvFullFirst(v){if(typeof asuCheck!=='function')return false;const r=await asuCheck(true),b=r&&r.offered;
  return!!(b&&r.canInstall&&r.decision&&r.decision.kind==='full'&&updCmp(updV(String(b.page||b.version||'0')),updV(String(v)))>=0)}
{const H=window.audiolabHost,_urU=H&&H.updateReady;if(_urU)H.updateReady=function(v,notes){const t=this,a=arguments;if(!(typeof asuOn==='function'&&asuOn()))return _urU.apply(t,a);
  UPD.ready={v:String(v),notes:notes||''};upvFullFirst(v).then(ok=>{if(!ok)_urU.apply(t,a)}).catch(()=>{try{_urU.apply(t,a)}catch(e){}});return true}}
/* Update now on a UI update while a full update with the same or a newer UI is known: the full one runs instead */
try{const _uyU=uywAct;uywAct=async function(k){const i=UYW.i;if(k==='go'&&i&&i.kind==='ota'&&typeof NBU!=='undefined'&&NBU.r&&NBU.r.offered&&NBU.r.canInstall&&NBU.r.decision&&NBU.r.decision.kind==='full'&&updCmp(updV(String(NBU.r.offered.page||'0')),updV(i.to))>=0&&typeof asuCheck==='function'){
    const r=await asuCheck(true);if(r&&UYW.i&&UYW.i.kind==='full')return;}return _uyU.apply(this,arguments)}}catch(e){}
/* (3) the Updates window: a few short points since the version you have */
function upvUpd(){const d=document.getElementById('updDlg');if(!d||(typeof UPDV2!=='undefined'&&UPDV2.rev))return;const n=d.querySelector('.updn');if(!n)return;
  const r=UPD.r||{},o=typeof NBU!=='undefined'&&NBU.r&&NBU.r.offered,inst=updV(r.installed||VERSION);let to=updV(r.latest||'');if(o&&o.page&&(!to||updCmp(o.page,to)>0))to=updV(String(o.page));
  if(!UPV.tried)upvLoad().then(L=>{if(L&&L.length)try{updPaint()}catch(e){}}).catch(()=>{});
  if(!to||updCmp(to,inst)<=0)return;const S=upvList(inst,to,999);if(!S.all)return;
  n.innerHTML=`<h5>New since ${esc(inst)} · ${S.all} change${S.all>1?'s':''}</h5>`+upvUl(S,'upvl');n.hidden=false;n.style.display='';n.style.setProperty('max-height','none','important');n.style.overflow='visible'}
try{const _upU=updPaint;updPaint=function(){const ret=_upU.apply(this,arguments);try{upvUpd()}catch(e){}return ret}}catch(e){}
/* the "update available" windows (UI and full app): the same short points */
function upvUyw(){const m=document.getElementById('uywM'),i=UYW.i;if(!m||!i||(i.kind!=='full'&&i.kind!=='ota'))return;const sec=m.querySelector('.uywsc');if(!sec)return;
  const from=updV(i.kind==='full'?VERSION:(i.from||VERSION)),to=updV(i.kind==='full'?(i.page||i.to):i.to);
  if(!UPV.tried)upvLoad().then(L=>{if(L&&L.length&&UYW.open)try{uywPaint()}catch(e){}}).catch(()=>{});
  const S=upvList(from,to,999);if(!S.all)return;sec.innerHTML=`<div class="uywsec"><h5>New since ${esc(from)} · ${S.all} change${S.all>1?'s':''}</h5>${upvUl(S,'uywnl upvl')}</div>`}
try{const _uwU=uywPaint;uywPaint=function(){const ret=_uwU.apply(this,arguments);try{upvUyw()}catch(e){}return ret}}catch(e){}
/* (2) a full update remembers what it should end on ... */
try{const _uzU=updzRestart;updzRestart=function(kind,v){try{if(kind==='full'){const b=typeof NBU!=='undefined'&&NBU.r&&NBU.r.offered;
    localStorage.setItem('al-upv-exp',JSON.stringify({to:updV(String(b&&b.page||v||'')),shell:updV(String(b&&b.shell||'')),engine:String(b&&b.engineVersion||''),from:VERSION,t:Date.now()}))}}catch(e){}
  return _uzU.apply(this,arguments)}}catch(e){}
/* ... and checks it after the restart */
async function upvVerify(){let j=null;try{j=JSON.parse(localStorage.getItem('al-upv-exp')||'null')}catch(e){}if(!j)return null;try{localStorage.removeItem('al-upv-exp')}catch(e){}
  if(Date.now()-(+j.t||0)>18e5)return null;const D=window.audiolabDesktop;let sh='';try{sh=updV(String(D&&D.version?await D.version():''))}catch(e){}
  const okUi=!j.to||updCmp(VERSION,j.to)>=0,okApp=!j.shell||!sh||updCmp(sh,j.shell)>=0;
  if(okUi&&okApp){try{await upvLoad()}catch(e){}const S=upvList(j.from,VERSION,999);
    const c=updNote(`<b>Fortuan is now version ${esc(VERSION)}</b><small>${sh?'App '+esc(sh):''}${j.engine?(sh?', ':'')+'421Thalamus '+esc(j.engine):''}. Your songs are back as they were.</small>${S.all?'<small>New since '+esc(j.from)+':</small>'+upvUl(S,'upvc'):''}<div><button data-u="ok">OK</button><button data-u="new" class="pri">All changes</button></div>`,45000);
    c.onclick=e=>{const b=e.target.closest('button');if(!b)return;c.hidden=true;if(b.dataset.u==='new')updOpen()};return'ok'}
  let why='';try{const r=typeof nbuGet==='function'?await nbuGet(true):null,L=r&&r.lastInstall;if(L&&/^fail/.test(L.result||''))why=String(L.result).replace(/^fail:\s*/,'')}catch(e){}
  const c=updNote(`<b>The update to ${esc(j.to||j.shell)} did not apply</b><small>Fortuan is still version ${esc(VERSION)}${sh?' (app '+esc(sh)+')':''}.${why?' Reason: '+esc(why)+'.':''} Nothing was lost.</small><div><button data-u="ok">Close</button><button data-u="retry" class="pri">Try again</button></div>`);
  c.onclick=e=>{const b=e.target.closest('button');if(!b)return;c.hidden=true;if(b.dataset.u==='retry')updOpen()};return'fail'}
setTimeout(()=>{upvVerify().catch(()=>{})},3500);
/* the UI update's own "was updated" card gets the same short points */
{let jd=null;try{jd=JSON.parse(localStorage.getItem('al-upd-done')||'null')}catch(e){}
  if(jd&&jd.from&&Date.now()-(+jd.t||0)<600000&&updCmp(VERSION,jd.from)>0)Promise.all([upvLoad().catch(()=>[]),new Promise(r=>setTimeout(r,2700))]).then(()=>{const c=document.getElementById('updCard');
    if(!c||c.hidden||c.querySelector('.upvc')||!/was updated to version/.test(c.textContent))return;const S=upvList(jd.from,VERSION,999);if(!S.all)return;
    const dv=c.querySelector('div');if(dv)dv.insertAdjacentHTML('beforebegin','<small>New since '+esc(jd.from)+':</small>'+upvUl(S,'upvc'))})}
{const st=document.createElement('style');st.textContent='.upvl,.upvc{margin:0;list-style:disc;display:block;overflow-y:auto;overscroll-behavior:contain;padding:14px 10px 14px 20px;font-size:var(--fs2);line-height:1.45;color:#dfe2ea;-webkit-mask-image:linear-gradient(transparent,#000 14px,#000 calc(100% - 14px),transparent);mask-image:linear-gradient(transparent,#000 14px,#000 calc(100% - 14px),transparent)}.updn ul.upvl{max-height:min(38vh,300px);list-style:disc;display:block;padding:14px 10px 14px 22px}.updn .upvl li{font-size:var(--fs2);line-height:1.45;color:#dfe2ea}.upvc{max-height:150px;font-size:var(--fs1)}.upvl li,.upvc li{margin:0 0 9px;padding-left:2px;overflow-wrap:anywhere}.upvl li::marker,.upvc li::marker{color:#7be0b0}.upvl li:last-child,.upvc li:last-child{margin-bottom:0}.uywnl.upvl{display:block;padding:14px 12px 14px 26px}'
document.head.appendChild(st)}
window.UPV_HOOKS={verify:upvVerify,list:upvList,load:upvLoad,short:upvShort,fullFirst:upvFullFirst,ver:()=>VERSION,kind:()=>UYW.i&&UYW.i.kind,uyw:(o)=>{Object.assign(UYW.i||{},o||{});uywPaint()}};   /* tests (tools/feature-lab/upv/upv_test.py) */
/* ===== end of task UPV ===== */
