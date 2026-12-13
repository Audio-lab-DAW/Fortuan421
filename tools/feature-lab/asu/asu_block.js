/* ===== task ASU (Ilja, 13 Dec 2026: "update the app shell every time it makes sense"). The app now looks for a newer native build by
   itself (a new app shell and/or 421Thalamus engine: desktop/native-update.js, al:nu-check, the feed the build workflow publishes):
   30 s after start, then once an hour while the window is shown, and when the window comes to the front after an hour. When one is
   there and this app can replace itself, the centred update window (uyw) opens: "New app update available", Later / Update now (while
   something plays only the badge shows, as for page updates). Update now = the existing full update (task UPD's nbfull path): download
   with progress, size and sha256 checked, every open song saved with a Time Machine snapshot, then the app restarts into the new build.
   Mac: the swap script replaces the app (ad hoc signature; a file the app downloads itself carries no quarantine mark); Windows: the
   checked installer runs silently and opens the new app. The shell's "needs a new app" notice goes to the same window when a full build
   is on offer (before, the Mac said "download it from the Releases page" and Windows waited for a download that never came).
   Off switch: UI.asuX=false. Timers: one hourly check (network only, no drawing), nothing per frame. */
const ASU={at:0,busy:false,off:null};
function asuOn(){const D=window.audiolabDesktop;return!!(D&&D.nativeUpdateCheck&&D.nativeUpdateInstall&&D.nativeUpdateRestart)&&!(typeof UI!=='undefined'&&UI.asuX===false)}
async function asuCheck(force){if(!asuOn()||ASU.busy||typeof nbuGet!=='function')return null;if(!force&&Date.now()-ASU.at<36e5)return null;
  if(typeof NBU!=='undefined'&&NBU.ist&&/download|unpack|ready|restart/.test(NBU.ist.stage||''))return NBU.r;   /* an update is already on its way */
  ASU.busy=true;ASU.at=Date.now();let r=null;try{r=await nbuGet(true)}catch(e){r=null}finally{ASU.busy=false}
  const d=r&&r.decision||{},b=r&&r.offered;if(!r||!r.nativeTest||d.kind!=='full'||!b||!r.canInstall)return null;
  const to=String(b.shell||b.version||'');if(UYW.i&&UYW.i.kind==='full'&&UYW.i.to===to)return r;
  uywShow({kind:'full',to,from:String(r.installed&&r.installed.shell||''),notes:String(b.notes||''),page:String(b.page||''),engine:String(b.engineVersion||''),size:+b.size||0});return r}
function asuListen(){const D=window.audiolabDesktop;if(ASU.off||!D||!D.onNativeUpdate)return;
  ASU.off=D.onNativeUpdate(()=>{Promise.resolve().then(()=>{try{if(UYW.open&&UYW.i&&UYW.i.kind==='full')uywPaint()}catch(e){}})})}
/* the window for kind 'full' */
try{const _uwA=uywPaint;uywPaint=function(){const ret=_uwA.apply(this,arguments);try{const m=document.getElementById('uywM'),i=UYW.i;if(!m||!i||i.kind!=='full')return ret;
    const B=(k,t,tip,p)=>`<button type="button" data-uy="${k}"${p?' class="pri"':''}${tip?' title="'+esc(tip)+'"':''}>${t}</button>`,MB=x=>((+x||0)/1048576).toFixed(0);
    const I=(typeof NBU!=='undefined'&&NBU.ist)||null,st=I&&I.stage||'',from=updV(i.from||''),to=updV(i.to);let pc=-1;
    let sub='A new Fortuan 4:2:1 app'+(i.engine?' with 421Thalamus '+i.engine:'')+'. Your open songs are saved, the app restarts by itself and opens them again.';
    let btn=B('later','Later','Keep working. The badge at the top right keeps the update ready. This window does not open again for this version.')+B('full','Update now','Download the new app, save your songs and restart into it'+(i.size?' ('+MB(i.size)+' MB)':''),1);
    if(st==='download'){pc=I.size?Math.min(100,Math.round(100*(I.got||0)/I.size)):0;sub='Downloading the new app: '+pc+'% ('+MB(I.got)+' of '+MB(I.size||i.size)+' MB). Keep working, nothing changes yet.';btn=B('nbcancel','Cancel','Stop the download. This app stays as it is.')}
    else if(st==='unpack'){sub='Checking the new app…';btn=''}
    else if(st==='failed'){sub='The update stopped'+(I.why==='checksum'?': the download did not match its checksum':I.why==='space'?': not enough free disk space':I.why==='cancelled'?': you cancelled it':I.why==='http'?': GitHub could not deliver the file':'')+(I.error&&I.why!=='cancelled'?' ('+String(I.error).slice(0,160)+')':'')+'. This app is unchanged.';btn=B('x','Close')+B('full','Try again','',1)}
    if(typeof UPDZ!=='undefined'&&UPDZ.st){sub=UPDZ.msg;btn=UPDZ.st==='wait'?B('updzCancel','Do not restart')+B('x','Close','',1):UPDZ.st==='later'?B('later','Later')+B('updzGo','Update now','',1):UPDZ.st==='fail'?B('x','Close')+B('updzGo','Try again','',1):''}
    const R=Array.isArray(UYW.rel)?UYW.rel:[],cl=x=>String(x||'').trim().replace(/^\(task [^)]*\)\s*:?\s*/i,'').replace(/\.$/,'');
    const L=i.page?R.filter(n=>updCmp(n.v,VERSION)>0&&updCmp(n.v,i.page)<=0).slice(0,40).map(n=>[n.v,cl(n.t)]).filter(x=>x[1]):[];
    const sh=L.length?L:String(i.notes||'').split(/\n+/).map(x=>cl(x)).filter(Boolean).slice(0,3).map(x=>['',x]);
    m.querySelector('.uywbody').innerHTML=`<h3 id="uywT">New app update available</h3><p class="uywsub">${esc(sub)}</p>
      <div class="uywv" title="The app you have now and the new one"><span><small>You have</small><b>${esc(from||'?')}</b></span><i aria-hidden="true">→</i><span class="new"><small>New</small><b>${esc(to)}</b></span></div>
      ${pc>=0?`<progress max="100" value="${pc}" style="width:100%;margin:2px 0 8px"></progress>`:''}
      <div class="uywsc">${sh.length?`<div class="uywsec"><h5>${L.length>1?'New since '+esc(VERSION)+' · '+L.length+' changes':'New'}</h5><ul class="uywnl">${sh.map(x=>`<li>${x[0]?'<b>'+esc(x[0])+'</b> ':''}${esc(x[1])}</li>`).join('')}</ul></div>`:''}</div>
      <div class="uywb">${btn}</div>`}catch(e){}return ret}}catch(e){}
/* its buttons: Update now runs the full update the Updates window uses (download, check, save, restart) */
try{const _uyA=uywAct;uywAct=async function(k){const i=UYW.i;if(!i||i.kind!=='full')return _uyA.apply(this,arguments);
  if(typeof updzCtl==='function'&&updzCtl(k))return;
  if(k==='x'||k==='later'){if(typeof NBU!=='undefined'&&NBU.ist&&NBU.ist.stage==='failed')NBU.ist=null;return _uyA.apply(this,arguments)}
  if(k==='nbcancel'){try{await window.audiolabDesktop.nativeUpdateCancel()}catch(e){}return}
  if(k!=='full')return _uyA.apply(this,arguments);
  if(typeof UPDZ!=='undefined'&&/^(go|ask)$/.test(UPDZ.st))return;if(uywBusy()){toast('Stop playback, recording or the export first.');return}
  asuListen();if(typeof NBU!=='undefined'&&NBU.ist&&NBU.ist.stage==='failed')NBU.ist=null;
  if(!(NBU.r&&NBU.r.offered))await asuCheck(true);if(!(NBU.r&&NBU.r.offered&&NBU.r.canInstall)){toast('The new app is not on offer any more. Check for updates again.');return}
  try{await updAct('nbfull')}catch(e){}try{uywPaint()}catch(e){}}}catch(e){}
/* the shell's "this page needs a new app" notice: the full update in the same window, when one is on offer */
{const H=window.audiolabHost,_au=H&&H.appUpdate;if(_au)H.appUpdate=function(o){if(!asuOn()||(o&&o.stage==='ready'))return _au.apply(this,arguments);const t=this,a=arguments;
  asuCheck(true).then(r=>{if(!r)_au.apply(t,a)}).catch(()=>{try{_au.apply(t,a)}catch(e){}});return true}}
if(asuOn()){setTimeout(()=>asuCheck(true),30000);setInterval(()=>{if(!document.hidden)asuCheck(false)},36e5);window.addEventListener('focus',()=>asuCheck(false))}
window.ASU_HOOKS={check:asuCheck,on:asuOn};   /* tests (tools/feature-lab/asu/asu_test.py) */
/* ===== end of task ASU ===== */
