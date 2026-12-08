/* ===== task UPD (the user, 4 Dec 02:43 Brussels: "it says it's updated, but then it isn't"; his yes 03:18). What was wrong: the full
   update quit through the usual "Save before quitting?" question, and that question sat UNDER the update window (z-index 9700 against
   2147480500), so nothing happened; a second click hit "Quit again = quit now" and started a second swap. Now one click on Update
   downloads, applies and restarts into the new version, for both apps and both kinds:
   - PAGE UPDATE (a new index.html): download, then the restart below; the shell checks the new page's VERSION (desktop/main.js).
   - FULL UPDATE (Native Test: a new app or engine): desktop/native-update.js prepares the new app ({prepare:true}), then
     nativeUpdateRestart puts it in place and quits once, without a second question; the swap script opens the new app.
   - The Developer Release's Windows app: installApp({asked:true}).
   Before every restart: never while playing, recording or exporting (it says it restarts when stopped, and then does); songs with
   unsaved changes: one question "Save and restart now?", shown above the update window. "Updated" is said only by the new version
   once it runs; a restart that did not take says so in one sentence with Retry. Older shells: their quit question is answered by
   updzQuit (the page asked already) and is raised above the update window when it does appear. */
const UPDZ={wait:0,go:0,kind:'',v:'',run:null,st:'',msg:'',tm:0};
function updzBusy(){try{if(typeof uywBusy==='function'&&uywBusy())return true;if(typeof NBX!=='undefined'&&NBX.busy)return true;if(typeof NBR!=='undefined'&&NBR.on)return true}catch(e){}return false}
function updzDirty(){try{saveProjects()}catch(e){}try{return(PJ&&PJ.list||[]).filter(p=>p.dirty)}catch(e){return[]}}
function updzTop(on){const c=document.getElementById('cdlg');if(c)c.classList.toggle('updzTop',!!on)}
function updzVv(){return typeof updV==='function'?updV(UPDZ.v):UPDZ.v}
/* st: 'wait' (busy), 'ask' (the question is open), 'later' (Cancel at the question), 'go' (restarting), 'fail' */
function updzSay(st,msg){const was=UPDZ.st;UPDZ.st=st;UPDZ.msg=msg||'';try{updPaint()}catch(e){}try{if(document.getElementById('uywM'))uywPaint()}catch(e){}
  /* while it waits, a card says so too (the "is ready" window folds away while something plays) */
  try{if(st==='wait'){const c=updNote('<b>'+esc(UPDZ.msg)+'</b><div><button data-u="no">Do not restart</button></div>');c.onclick=e=>{const b=e.target.closest('button');if(b){c.hidden=true;updzCtl('updzCancel')}}}
    else if(was==='wait'){const c=document.getElementById('updCard');if(c)c.hidden=true}}catch(e){}}
async function updzRestart(kind,v,run){
  UPDZ.kind=kind;UPDZ.v=String(v||'');UPDZ.run=run;clearInterval(UPDZ.wait);clearTimeout(UPDZ.tm);const vv=updzVv();
  if(updzBusy()){updzSay('wait','Fortuan 4:2:1 restarts into version '+vv+' as soon as playback, recording or the export stops.');
    UPDZ.wait=setInterval(()=>{if(UPDZ.st!=='wait'){clearInterval(UPDZ.wait);return}if(!updzBusy()){clearInterval(UPDZ.wait);updzRestart(UPDZ.kind,UPDZ.v,UPDZ.run)}},500);return 'wait'}
  const D=updzDirty();
  if(D.length){updzSay('ask','Waiting for your answer…');updzTop(true);let a=null;
    try{a=await askChoice('Save and restart now?',(D.length>1?D.map(p=>'“'+p.name+'”').join(', ')+' have':'“'+D[0].name+'” has')+' changes that are not saved to a file. Fortuan 4:2:1 saves '+(D.length>1?'them':'it')+', restarts into version '+vv+' and opens your songs again. Restart without saving keeps the changes in Fortuan 4:2:1\'s own storage and the Time Machine, but not in your song file.',[{label:'Cancel',v:null},{label:'Restart without saving',v:'nosave',cls:'updqNo'},{label:'Save and restart',v:'yes',cls:'pri'}])}catch(e){a=null}finally{updzTop(false)}
    if(!a){updzSay('later','Version '+vv+' is ready. Fortuan 4:2:1 restarts into it when you click Restart now.');return 'later'}
    if(a==='nosave'){if(updzBusy())return updzRestart(kind,v,run)}else{   /* task UPDQ: Restart without saving skips the file save */
    const cur=PJ.cur;for(const p of D){if(p.id!==PJ.cur)switchProject(p.id);let ok=false;try{ok=await writeProject(p,false)}catch(e){}
      if(!ok){updzSay('later','The song was not saved, so Fortuan 4:2:1 did not restart. Version '+vv+' stays ready.');return 'later'}}
    try{if(PJ.cur!==cur&&PJ.list.some(p=>p.id===cur))switchProject(cur)}catch(e){}
    if(updzBusy())return updzRestart(kind,v,run)}}
  updzSay('go','Restarting into version '+vv+'…');UPDZ.go=Date.now();
  try{window.audiolabHost.beforeReload()}catch(e){}
  let r;try{r=await run()}catch(e){r={ok:false,error:String(e&&e.message||e)}}
  if(r&&r.ok!==false){/* the restart ends this page; if it is still here after 25 s, it did not happen */
    UPDZ.tm=setTimeout(()=>{if(UPDZ.st==='go'){UPDZ.go=0;updzSay('fail','Fortuan 4:2:1 did not restart into version '+vv+'. Click Try again.')}},25000);return 'go'}
  UPDZ.go=0;updzSay('fail','The update could not be put in place'+(r&&r.error?' ('+String(r.error).slice(0,160)+')':'')+'. Click Try again.');return 'fail'}
function updzPage(v){return async()=>({ok:await updApply(v,false)})}
/* the Updates window (Check for updates): our state above the buttons */
try{const _upZ=updPaint;updPaint=function(){const ret=_upZ.apply(this,arguments);try{const d=document.getElementById('updDlg');if(!d||!UPDZ.st)return ret;
    const s=d.querySelector('.upds'),cb=d.querySelector('.cdb'),B=(k,t,p)=>'<button data-up="'+k+'"'+(p?' class="pri"':'')+'>'+t+'</button>';
    const cls={wait:'busy',ask:'busy',go:'busy',later:'new',fail:'err'}[UPDZ.st]||'info';
    if(s){s.className='upds '+cls;s.innerHTML=(cls==='busy'&&typeof mdOrb==='function'?mdOrb(16,null,'Working'):'')+'<span>'+esc(UPDZ.msg)+'</span>'}
    if(cb)cb.innerHTML=UPDZ.st==='wait'?B('updzCancel','Do not restart')+B('x','Close',1):UPDZ.st==='later'?B('x','Later')+B('updzGo','Restart now',1):UPDZ.st==='fail'?B('x','Close')+B('updzGo','Try again',1):''}catch(e){}return ret}}catch(e){}
/* the "is ready" window (uyw) */
try{const _uwZ=uywPaint;uywPaint=function(){const ret=_uwZ.apply(this,arguments);try{const m=document.getElementById('uywM');if(!m||!UPDZ.st)return ret;
    const sub=m.querySelector('.uywsub'),b=m.querySelector('.uywb'),B=(k,t,p)=>'<button type="button" data-uy="'+k+'"'+(p?' class="pri"':'')+'>'+t+'</button>';
    if(sub)sub.textContent=UPDZ.msg;if(b)b.innerHTML=UPDZ.st==='wait'?B('updzCancel','Do not restart')+B('x','Close',1):UPDZ.st==='later'?B('later','Later')+B('updzGo','Restart now',1):UPDZ.st==='fail'?B('x','Close')+B('updzGo','Try again',1):''}catch(e){}return ret}}catch(e){}
function updzCtl(k){if(k==='updzGo'){if(UPDZ.run)updzRestart(UPDZ.kind,UPDZ.v,UPDZ.run);return true}
  if(k==='updzCancel'){clearInterval(UPDZ.wait);updzSay('later','Version '+updzVv()+' is ready. Fortuan 4:2:1 restarts into it when you click Restart now.');return true}return false}
try{const _uaZ=updAct;updAct=async function(k){const D=window.audiolabDesktop;
  if(updzCtl(k))return;
  if(k==='x'&&/^(later|fail)$/.test(UPDZ.st)){UPDZ.st='';if(typeof NBU!=='undefined'&&NBU.ist&&NBU.ist.stage==='ready')NBU.ist=null}
  if(k==='x'&&UPDZ.st==='wait'){try{toast('Fortuan 4:2:1 restarts into version '+updzVv()+' when playback, recording or the export stops.',{upd:1})}catch(e){}}
  if((k==='go'||k==='nbfull'||k==='nbback')&&/^(go|ask)$/.test(UPDZ.st))return;
  if(k==='go'&&D&&D.updateCheck){const my=++UPD.seq;UPD.busy='down';UPDZ.st='';updPaint();let x;try{x=await D.updateCheck({download:true})}catch(e){x={status:'error',reason:'timeout'}}if(my!==UPD.seq)return;
    UPD.r=Object.assign({shell:'new'},x);UPD.busy='';updPaint();if(x.status==='ready')updzRestart('page',x.latest,updzPage(x.latest));return}
  if(k==='nbfull'&&typeof NBU!=='undefined'){const r=NBU.r||{},b=r.offered;
    if(D&&b&&r.canInstall&&D.nativeUpdateRestart&&D.nativeUpdateInstall){UPDZ.st='';
      if(!nbuOff&&D.onNativeUpdate)nbuOff=D.onNativeUpdate(x=>{if(!x||!x.stage)return;if(x.stage==='failed'&&NBU.ist&&NBU.ist.stage==='failed')return;NBU.ist=Object.assign({},NBU.ist,x);try{updPaint()}catch(e){}});
      NBU.lastSeen=true;NBU.ist={stage:'download',got:0,size:b.size};updPaint();
      let a=null;try{a=await D.nativeUpdateInstall({tag:b.tag,sha256:b.sha256,busy:false,prepare:true})}catch(e){a={ok:false,why:'install',error:String(e&&e.message||e)}}
      if(!a||!a.ok){NBU.ist={stage:'failed',why:a&&a.why,error:a&&a.error};updPaint();return}
      NBU.ist={stage:'ready'};updzRestart('full',b.page||b.version,async()=>{const q=await D.nativeUpdateRestart({busy:updzBusy()});if(q&&q.ok)NBU.ist={stage:'ready'};return q});return}
    if(D&&b&&r.canInstall&&D.nativeUpdateInstall){/* an older shell: it downloads and quits by itself; ask first, its quit question is then answered */
      updzRestart('full',b.page||b.version,async()=>{await nbuInstall(false);const I=NBU.ist||{};return{ok:I.stage==='restart',error:I.error}});return}}
  if(k==='nbback'&&D&&D.nativeUpdateRollback&&typeof NBU!=='undefined'){const p=(NBU.r||{}).previous;
    updzRestart('back',p&&p.engine?'with engine '+p.engine:'the previous app',async()=>{const a=await D.nativeUpdateRollback({busy:updzBusy(),asked:true});return a&&a.ok?a:{ok:false,error:a&&a.error}});return}
  return _uaZ.apply(this,arguments)}}catch(e){}
try{const _uyZ=uywAct;uywAct=async function(k){const i=UYW.i,D=window.audiolabDesktop;
  if(updzCtl(k))return;if(k==='x'||k==='later'){if(/^(later|fail)$/.test(UPDZ.st))UPDZ.st='';return _uyZ.apply(this,arguments)}
  if((k==='go'||k==='install')&&/^(go|ask)$/.test(UPDZ.st))return;
  if(k==='go'&&i&&D&&D.applyUpdate){updzRestart('page',i.to,updzPage(i.to));return}
  if(k==='install'&&i&&D&&D.installApp){updzRestart('app',i.to,async()=>{await D.installApp({asked:true});return{ok:true}});return}
  return _uyZ.apply(this,arguments)}}catch(e){}
/* the quit question of an update: answered when the page asked already, raised above the update windows otherwise */
try{const H=window.audiolabHost,_qc=H.quitCheck;H.quitCheck=async function(){
  if(UPDZ.go&&Date.now()-UPDZ.go<600000){try{saveProjects()}catch(e){}try{saveUINow()}catch(e){}return true}
  const up=!!(document.getElementById('updDlg')||document.getElementById('uywM'));if(up)updzTop(true);
  try{return await _qc.apply(this,arguments)}finally{if(up)updzTop(false)}}}catch(e){}
/* after a restart: an update that did not take effect says so, with Retry (the shell's check, or the version we wanted) */
{let j=null;try{j=JSON.parse(localStorage.getItem('al-upd-done')||'null')}catch(e){}
  setTimeout(async()=>{try{const D=window.audiolabDesktop;if(!D)return;let ap=null;try{ap=D.updateApplied?await D.updateApplied():null}catch(e){}
    const want=ap&&ap.ok===false&&Date.now()-(ap.at||0)<600000?ap.want:j&&j.to&&Date.now()-j.t<600000&&updCmp(VERSION,j.to)<0?j.to:'';if(!want)return;
    const c=updNote(`<b>The update to version ${esc(updV(want))} did not take effect</b><small>Fortuan 4:2:1 is still version ${esc(VERSION)}. Nothing was lost.</small><div><button data-u="ok">Close</button><button data-u="retry" class="pri">Retry</button></div>`);
    c.onclick=e=>{const b=e.target.closest('button');if(!b)return;c.hidden=true;if(b.dataset.u==='retry')updOpen()}}catch(e){}},3000)}
window.UPD_HOOKS={state:()=>({st:UPDZ.st,msg:UPDZ.msg,v:UPDZ.v})};   /* tests (tools/ui-tests/taskUPD_electron.js) read the restart state */
{const st=document.createElement('style');st.textContent='#cdlg.modal.updzTop,#cdlg.updzTop{z-index:2147480700!important;background:rgba(4,5,8,.55)!important}#cdlg.updzTop>.sheet{width:min(500px,92vw)!important;height:auto!important;min-width:0!important;min-height:0!important;resize:none!important;background:rgb(var(--gtr2,18,19,24))!important;background-image:none!important;opacity:1!important;border:1px solid rgba(255,255,255,.16)!important;border-radius:14px!important;box-shadow:0 24px 70px rgba(0,0,0,.7)!important;padding:22px 22px 16px!important;display:grid!important;grid-template-rows:none!important;gap:8px!important;justify-items:start!important}#cdlg.updzTop>.sheet>*{position:static!important}#cdlg.updzTop .cdb{display:flex!important;flex-wrap:wrap;gap:8px!important;justify-content:flex-end!important;width:100%!important;margin-top:10px!important}#cdlg.updzTop .cdb>button:first-child{margin-right:auto}#cdlg.updzTop .cdk{justify-self:center}#cdlg .cdi[hidden]{display:none!important}'/* task UPDQ */;document.head.appendChild(st)}
