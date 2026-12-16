/* ===== task CXM (Ilja, 16 Dec 2026, 21:49 Brussels: "How do you connect your microphone to Cortex? There should be a microphone section
   where you can choose your microphones and also test which one is working"). Three parts:
   (1) Cortex's Input tab gets a Microphone box: the input device (the app's one input, the same as Settings > Inputs "Record from"),
   the channel (left, right or both), Listen (the engine hears the microphone on this Cortex track, src Audio) and Test (a level bar and
   a plain state: permission needed / no signal / working). Listen puts the track in 421Thalamus's input monitoring list as mode In,
   exactly like the Sing device (task SNG3): the engine hands the input to Cortex (alengine 1.51, cortexIn). Test opens the chosen
   input in the page for 8 s and reads it with the shared mtrPeak; its bar is one fixed box whose background moves (no size change),
   drawn by one requestAnimationFrame chain that runs only during a test, at most 30 a second (pcuCap), and stops by itself.
   (2) Cortex's "plays in 421Thalamus only" notice says why when it is the desktop app: the engine is too old (an app that did not
   update itself) or 421Thalamus is not running. The Real instruments box says "update the app" there instead of "desktop app".
   (3) Updates window: app shells up to about 1.518 check their own name against "Fortuan 4:2:1 Alpha", which stopped matching when the
   name became just "Fortuan" (14 Dec), so they never offer the full update and say "up to date" while the engine stays old. The page
   (which these shells still update) now sees that (nativeUpdateCheck answers nativeTest:false in the native app) and offers a
   download of the full app instead. Off switch: UI.cxmX=true (all three parts). ===== */
const CXM={on:new Set(),test:null,st:new Map(),perm:'',raf:0,ins:null,insAt:0};
function cxmOff(){try{return!!UI.cxmX}catch(e){return false}}
function cxmIsNative(){const D=window.audiolabDesktop;return!!(D&&D.isDesktop&&D.nativeEngine)}
/* the engine can hand the input to Cortex (caps cortexIn); asks through crxReady's caps */
function cxmCan(){try{return crxReady()&&!!(CRX.cap&&CRX.cap.cortexIn)}catch(e){return false}}
function cxmWant(t){try{return!!(!cxmOff()&&t&&t.kind==='inst'&&t.inst&&t.inst.preset==='cortex'&&CXM.on.has(String(t.id))&&(t.inst.src==='Audio'||t.inst.src==='Sidechain')&&cxmCan())}catch(e){return false}}
function cxmHeard(t){try{return!!(t&&typeof NBMO!=='undefined'&&NBMO.ids.has(String(t.id))&&cxmWant(t))}catch(e){return false}}
{const _m=nbMonMode;nbMonMode=function(t){const r=_m.apply(this,arguments);try{if(r==='off'&&cxmWant(t))return'in'}catch(e){}return r}}
/* the input list (labels need the microphone permission once; without it the list still shows "System default") */
async function cxmScan(force){if(!force&&CXM.ins&&performance.now()-CXM.insAt<4000)return CXM.ins;
  try{const ds=await navigator.mediaDevices.enumerateDevices();CXM.ins=ds.filter(d=>d.kind==='audioinput'&&d.deviceId&&d.deviceId!=='default'&&d.deviceId!=='communications').map(d=>({id:d.deviceId,label:d.label||''}));CXM.insAt=performance.now()}catch(e){CXM.ins=CXM.ins||[]}
  try{if(navigator.permissions&&navigator.permissions.query){const p=await navigator.permissions.query({name:'microphone'});CXM.perm=p&&p.state||''}}catch(e){}
  return CXM.ins}
/* the state line of a track: [class, text] */
function cxmState(t){const id=String(t.id),T=CXM.test,s=CXM.st.get(id);
  if(T&&T.id===id){if(T.err)return['bad',T.err];if(!T.an)return['busy','Opening the input…'];return T.sig?['ok','Working: the input hears you']:['warn','No signal yet: sing, speak or play into it']}
  if(CXM.perm==='denied')return['bad',cxmIsNative()?'Microphone access is off for Fortuan: allow it in System Settings > Privacy & Security > Microphone':'Microphone access is blocked for this page: allow it in the browser']
  if(CXM.on.has(id)){if(!window.audiolabDesktop)return['warn','Cortex sounds only in the desktop app (421Thalamus); Test still shows the level here'];
    if(!cxmCan())return['warn','421Thalamus here cannot listen yet: update the app'];
    if(cxmHeard(t)){let r=-100;try{const D=CRX_HOOKS.report&&CRX_HOOKS.report();if(D&&D.ld!=null)r=+D.ld}catch(e){}return r>-99?['ok','Listening: 421Thalamus hears you'] : ['ok','Listening: sing or play into it']}
    return['busy','Starting to listen…']}
  if(s&&s.last)return s.last;
  return['idle',CXM.perm==='granted'?'Pick an input, then Test or Listen':'Press Test to allow the microphone and check the level']}
function cxmBox(t,I){const id=String(t.id),L=CXM.ins||[],cur=UI.inDev||'',ch=UI.inCh||'st',on=CXM.on.has(id),T=CXM.test&&CXM.test.id===id,st=cxmState(t);
  if(!CXM.ins)queueMicrotask(()=>cxmScan(true).then(()=>{try{renderFx()}catch(e){}}));
  let o='<option value=""'+(cur?'':' selected')+'>System default</option>';
  L.forEach((d,i)=>{o+='<option value="'+esc(d.id)+'"'+(d.id===cur?' selected':'')+'>'+esc(d.label||('Input '+(i+1)))+'</option>'});
  if(cur&&!L.some(d=>d.id===cur))o+='<option value="'+esc(cur)+'" selected>Chosen input (not connected)</option>';
  const chs=[['st','Both (mono mix)'],['l','Left (input 1)'],['r','Right (input 2)']].map(c=>'<option value="'+c[0]+'"'+(c[0]===ch?' selected':'')+'>'+c[1]+'</option>').join('');
  return'<section class="phis cxm" data-ps="Microphone" data-cxmt="'+esc(id)+'"><span class="phih">Microphone</span><div class="cxmg">'
    +'<label class="phisel" title="The input Fortuan listens to and records from (the same setting as Settings > Inputs)"><span>Input device</span><select data-cxm="dev" aria-label="Input device">'+o+'</select></label>'
    +'<label class="phisel" title="Which channel of the input: a microphone on input 1 is Left"><span>Channel</span><select data-cxm="ch" aria-label="Input channel">'+chs+'</select></label>'
    +'<div class="cxmb"><button type="button" data-cxm="test" class="smtg'+(T?' on':'')+'" title="Opens the input for 8 seconds and shows its level">'+(T?'Stop test':'Test')+'</button>'
    +'<button type="button" data-cxm="listen" class="smtg'+(on?' on':'')+'" title="Cortex plays from this input (Input: Audio). The input goes through 421Thalamus, like a monitored track">'+(on?'Listening':'Listen')+'</button></div>'
    +'<div class="cxmm" title="Input level"><i></i></div><div class="cxms '+st[0]+'" role="status">'+esc(st[1])+'</div></div></section>'}
/* the Input tab: the Microphone box goes first */
{const _p=phiPanel;phiPanel=function(r,t,I){const h=_p.apply(this,arguments);if(cxmOff()||!r||r.type!=='cortex'||!t)return h;
  const i=h.indexOf('<section class="phis" data-ps="Tracking">');if(i<0)return h;return h.slice(0,i)+cxmBox(t,I)+h.slice(i)}}
/* the level bar: background-position only (fixed box), 30 a second at most, only while a test runs */
const cxmDraw=pcuCap(function(){const T=CXM.test;if(!T)return;let el=T.el;if(!el||!el.isConnected){const b=document.querySelector('.cxm[data-cxmt="'+T.id+'"] .cxmm i');el=T.el=b||null}
  if(!T.an||!el)return;const lin=mtrPeak(T.an),db=lin>1e-6?20*Math.log10(lin):-90;T.pk=Math.max(db,(T.pk||-90)-1.2);
  const f=Math.max(0,Math.min(1,(T.pk+60)/60));el.style.backgroundPosition=((1-f)*100).toFixed(1)+'% 0';
  if(db>-50){T.hit=(T.hit||0)+1;if(T.hit>2&&!T.sig){T.sig=true;cxmLine(T.id)}}},31);
function cxmLine(id){const s=document.querySelector('.cxm[data-cxmt="'+id+'"] .cxms');if(!s)return;const t=S.tracks.find(x=>String(x.id)===id);if(!t)return;const st=cxmState(t);s.className='cxms '+st[0];s.textContent=st[1]}
function cxmFrame(){CXM.raf=0;const T=CXM.test;if(!T)return;if(performance.now()-T.t0>8000||document.hidden){cxmStop(true);return}cxmDraw();CXM.raf=requestAnimationFrame(cxmFrame)}
function cxmStop(done){const T=CXM.test;if(!T)return;CXM.test=null;if(CXM.raf){cancelAnimationFrame(CXM.raf);CXM.raf=0}
  try{T.src&&T.src.disconnect()}catch(e){}try{T.stream&&T.stream.getTracks().forEach(x=>x.stop())}catch(e){}
  if(T.el)T.el.style.backgroundPosition='100% 0';
  CXM.st.set(T.id,{last:T.err?['bad',T.err]:T.sig?['ok','Working: this input hears you. Press Listen to play Cortex from it']:['warn','No signal: check the cable, the channel or pick another input']});
  try{renderFx()}catch(e){}}
async function cxmTest(t){const id=String(t.id);if(CXM.test){const was=CXM.test.id;cxmStop(false);if(was===id)return}
  const T=CXM.test={id,t0:performance.now(),an:null,el:null,sig:false,err:'',pk:-90};try{renderFx()}catch(e){}
  try{const c=inCons();if(c.audio&&c.audio.deviceId)c.audio.deviceId={exact:UI.inDev};const st=await navigator.mediaDevices.getUserMedia(c);
    if(CXM.test!==T){st.getTracks().forEach(x=>x.stop());return}T.stream=st;ensureCtx();T.src=ctx.createMediaStreamSource(st);
    let node=T.src;const ch=UI.inCh||'st';if(ch!=='st'){const sp=ctx.createChannelSplitter(2);T.src.connect(sp);const an=ctx.createAnalyser();an.fftSize=1024;sp.connect(an,ch==='r'?1:0);T.an=an}
    else{const an=ctx.createAnalyser();an.fftSize=1024;node.connect(an);T.an=an}
    CXM.perm='granted';const had=(CXM.ins||[]).some(d=>d.label);await cxmScan(true);if(!had&&(CXM.ins||[]).some(d=>d.label)){try{renderFx()}catch(e){}}
    T.t0=performance.now();cxmLine(id);if(!CXM.raf)CXM.raf=requestAnimationFrame(cxmFrame)}
  catch(e){const n=e&&e.name||'';T.err=n==='NotAllowedError'||n==='SecurityError'?(cxmIsNative()?'Microphone access is off for Fortuan: allow it in System Settings > Privacy & Security > Microphone, then Test again':'Microphone access was not given: allow it in the browser, then Test again'):n==='NotFoundError'||n==='OverconstrainedError'?'This input is not connected: pick another one':'The input could not be opened ('+(e&&e.message||n||'error')+')';
    if(n==='NotAllowedError')CXM.perm='denied';cxmStop(false)}}
function cxmListen(t){const id=String(t.id);if(CXM.on.has(id)){CXM.on.delete(id);CXM.st.set(id,{last:['idle','Not listening. Input stays on '+(t.inst.src||'MIDI')]})}
  else{CXM.on.add(id);if(t.inst.src!=='Audio'&&t.inst.src!=='Sidechain'){pushUndo();t.inst.src='Audio';changed(false)}
    if(!window.audiolabDesktop)toast('Cortex sounds only in the desktop app (421Thalamus). The level test works here too.');
    else if(!cxmCan())toast(typeof NBE!=='undefined'&&NBE.on?'This app\'s 421Thalamus is too old for Cortex: update the app (Fortuan menu > Check for Updates).':'421Thalamus is not running: View > Start 421Thalamus Again.')}
  try{nbMonSync(true)}catch(e){}try{renderFx()}catch(e){}setTimeout(()=>{try{cxmLine(id)}catch(e){}},600)}
document.addEventListener('click',e=>{const b=e.target&&e.target.closest&&e.target.closest('.cxm [data-cxm]');if(!b||b.tagName!=='BUTTON')return;e.preventDefault();e.stopPropagation();
  const box=b.closest('.cxm'),t=S.tracks.find(x=>String(x.id)===box.dataset.cxmt);if(!t)return;if(b.dataset.cxm==='test')cxmTest(t);else if(b.dataset.cxm==='listen')cxmListen(t)},true);
document.addEventListener('change',e=>{const s=e.target&&e.target.closest&&e.target.closest('.cxm select[data-cxm]');if(!s)return;e.stopPropagation();const k=s.dataset.cxm;
  if(k==='dev'){UI.inDev=s.value||'';try{saveUI()}catch(x){}try{ADV.at=0}catch(x){}try{ifdSync()}catch(x){}toast(s.value?'Input chosen. Fortuan listens to and records from it now (also in Settings > Inputs).':'Inputs follow the system again.')}
  else if(k==='ch'){UI.inCh=s.value==='st'?'':s.value;try{saveUI()}catch(x){}}
  const box=s.closest('.cxm'),id=box&&box.dataset.cxmt;if(CXM.test&&CXM.test.id===id){const t=S.tracks.find(x=>String(x.id)===id);cxmStop(false);if(t)cxmTest(t)}
  try{nbMonSync(true)}catch(x){}},true);
try{navigator.mediaDevices&&navigator.mediaDevices.addEventListener&&navigator.mediaDevices.addEventListener('devicechange',()=>{CXM.insAt=0;cxmScan(true).then(()=>{try{if(document.querySelector('.cxm'))renderFx()}catch(e){}})})}catch(e){}
/* (2) the notice on Cortex's picture: why there is no sound in the desktop app */
function cxmWhy(){if(!window.audiolabDesktop)return'';if(typeof NBE==='undefined'||!NBE.on)return'421Thalamus is not running: View > Start 421Thalamus Again';
  if(CRX.caps===false){const v=NBE.info&&NBE.info.version?String(NBE.info.version).replace(/^alengine /,''):'';return'This app\'s 421Thalamus'+(v?' '+v:'')+' has no Cortex yet: update the app'}return''}
function cxmNotice(g,w,h){const why=cxmWhy();if(!why)return;g.fillStyle='rgba(7,8,12,.96)';g.fillRect(0,h-26,w,26);
  txt(g,'No sound yet: '+why,w/2,h-14,'rgba(255,255,255,.92)',10,'center');txt(g,'Fortuan menu > Check for Updates, or download the newest app',w/2,h-4,'rgba(255,255,255,.6)',8.5,'center')}
try{const _p2=CRXR.paint;CRXR.paint=function(g,w,h){const r=_p2.apply(this,arguments);try{if(!cxmOff()&&!crxReady())cxmNotice(g,w,h)}catch(e){}return r};
  const q=PHY.reg.cortex;if(q){const _q=q.paint;q.paint=function(g,w,h){const r=_q.apply(this,arguments);try{if(!cxmOff()&&!crxReady())cxmNotice(g,w,h)}catch(e){}return r};
    const _k=q.key;q.key=function(){return _k.apply(this,arguments)+'|'+cxmWhy()}}
  const _k2=CRXR.key;CRXR.key=function(){return _k2.apply(this,arguments)+'|'+cxmWhy()}}catch(e){console.warn('task CXM',e)}
{const _b=cxsBox;cxsBox=function(){const h=_b.apply(this,arguments);if(cxmOff()||!window.audiolabDesktop)return h;return h.replace('Download these in the desktop app.','This app is too old to download these: update it (Fortuan menu > Check for Updates).')}}
/* (3) the Updates window in an app whose own updater cannot see itself (old shells): offer the full app download */
function cxmStuck(){try{const D=window.audiolabDesktop,r=typeof NBU!=='undefined'&&NBU.r;if(cxmOff()||!D||!D.nativeEngine||!r||r.nativeTest!==false)return null;
  const sh=String(r.installed&&r.installed.shell||'').replace(/\.0$/,'');if(!sh)return null;return updCmp(updV(sh),updV(VERSION))<0?{shell:sh,engine:r.installed.engineVersion||''}:null}catch(e){return null}}
const CXM_DL='https://github.com/Audio-lab-DAW/Fortuan421/releases/latest';
try{const _up=updPaint;updPaint=function(){const ret=_up.apply(this,arguments);try{const dl=document.getElementById('updDlg'),s=cxmStuck();if(!dl||!s||UPD.busy)return ret;
  const sp=dl.querySelector('.upds>span:last-child'),bx=dl.querySelector('.upds');
  if(bx&&sp){bx.className='upds new';sp.textContent='Only the page of this app is up to date. The app itself is '+s.shell+(s.engine?' with 421Thalamus '+s.engine:'')+', and its own updater cannot install the full update (it was made before the name became just Fortuan). Download the newest Fortuan once and put it in Applications over this one; your projects stay, and updates install by themselves again after that.'}
  dl.querySelectorAll('.cdb [data-up="go"]').forEach(x=>x.remove());const cb=dl.querySelector('.cdb');
  if(cb&&!cb.querySelector('[data-cxmup]'))cb.insertAdjacentHTML('afterbegin','<button data-cxmup="1" class="pri">Download the full app</button>')}catch(e){}return ret}}catch(e){}
document.addEventListener('click',e=>{const b=e.target&&e.target.closest&&e.target.closest('#updDlg [data-cxmup]');if(!b)return;e.preventDefault();e.stopPropagation();try{window.open(CXM_DL,'_blank')}catch(x){}},true);
window.CXM_HOOKS={want:cxmWant,state:cxmState,stuck:cxmStuck,why:cxmWhy,S:CXM};   /* tests (tools/ui-tests/taskCXM.py) */
document.head.insertAdjacentHTML('beforeend','<style id="cxmCss">.phid .cxm .cxmg{display:grid;gap:5px;min-width:190px;max-width:240px}.phid .cxm .cxmb{display:flex;gap:6px}.phid .cxm .cxmb button{flex:1;height:22px;min-height:22px;font-size:10.5px;margin:0}'
  +'.phid .cxm .cxmm{position:relative;height:8px;border-radius:4px;overflow:hidden;background:linear-gradient(90deg,#3ecf8e 0 70%,#f5c84c 70% 88%,#ff5a50 88%)}'
  +'.phid .cxm .cxmm i{position:absolute;inset:0;background:linear-gradient(90deg,transparent 50%,rgba(10,11,14,.86) 50%);background-size:200% 100%;background-position:100% 0}'
  +'.phid .cxm .cxms{font-size:9.5px;line-height:1.3;white-space:normal;opacity:.85}.phid .cxm .cxms.ok{color:#7fd99a;opacity:1}.phid .cxm .cxms.warn{color:#f5c84c}.phid .cxm .cxms.bad{color:#ff7a70;opacity:1}</style>');
/* ===== end task CXM ===== */
