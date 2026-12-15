/* ===== task SAR (Ilja, 15 Dec 2026: "record samples from the computer itself ... I'm on YouTube, I press play and record on the DAW,
   and it records whatever I play on the computer"; nothing to install). An audio track can record "Computer audio" instead of its input:
   what this computer plays. The shell gives the operating system's own loopback (desktop/sar-capture.js: Windows WASAPI loopback,
   macOS 14.2+ Core Audio tap, macOS 13-14.1 ScreenCaptureKit); in a browser, getDisplayMedia's tab/screen audio.
   How it joins the existing recording: the loopback is a MediaStream given to the track as its input (t._mic), so lane J's recorder
   (ltRecPrep/ltRecSeg/ltRecEnd: live wave in the red box, takes on disk, loop passes) records it unchanged; 421Thalamus records only
   the other armed tracks (NB_HOOKS filter below). Never monitored (the computer already plays it; monitoring would feed back).
   The song is quiet while computer audio records (UI.sarSong=true keeps it audible), so the take holds only the computer's sound.
   After Stop: silence trimmed off both ends, the clip named "Computer audio 17:42", a WAV of it in the Sample browser folder
   "Computer recordings" (OPFS, kept with the app). Track menu: Record computer audio; Record button right-click; command rec.computer.
   No drawing, timer or loop of its own: zero cost until it records. Off: UI.sarX=false. Hooks SAR_HOOKS. Edit script tools/edits/sar/ ===== */
const SAR={ID:'fortuan:computer-audio',st:null,refs:0,err:'',cur:null,tm:null,quiet:null,qt:0,info:null,last:null,idle:0};
const sarOn=t=>!!(t&&t.kind==='audio'&&t.sar&&UI.sarX!==false);
const sarDesk=()=>{try{const D=window.audiolabDesktop;return D&&D.sar||null}catch(e){return null}};
const SAR_IC='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><rect x="1.5" y="2.5" width="13" height="8.5" rx="1.2"/><path d="M6 14h4M8 11v3"/><path d="M5 7.5 6.2 5.5 7.4 8.5 8.6 4.5 9.8 7.5 11 6.5" stroke-width="1.2"/></svg>';
/* the one live loopback stream; every user gets a clone, the stream stops a moment after the last clone stops (the Mac's indicator goes off) */
function sarClone(){const a=SAR.st.getAudioTracks()[0],c=a.clone(),s0=c.stop.bind(c);SAR.refs++;clearTimeout(SAR.idle);
 c.stop=function(){if(!c._sarS){c._sarS=1;SAR.refs--;sarIdle()}return s0()};return new MediaStream([c])}
function sarIdle(){clearTimeout(SAR.idle);if(SAR.refs>0)return;SAR.idle=setTimeout(()=>{if(SAR.refs>0||!SAR.st)return;try{SAR.st.getTracks().forEach(x=>x.stop())}catch(e){}SAR.st=null},1500)}
async function sarStatus(){const D=sarDesk();if(!D&&window.audiolabDesktop)return{ok:false,why:'old-app',platform:window.audiolabDesktop.platform||''};if(!D)return{ok:!!(navigator.mediaDevices&&navigator.mediaDevices.getDisplayMedia),platform:'web',how:'browser',perm:'ask'};
 try{SAR.info=await D.status()}catch(e){SAR.info={ok:false,why:'no-shell'}}return SAR.info}
async function sarOpen(){if(SAR.st&&SAR.st.getAudioTracks().some(x=>x.readyState==='live'))return sarClone();
 SAR.err='';const s=await sarStatus();if(!s||!s.ok){SAR.err=s&&s.why||'unsupported';throw new Error('computer audio: '+SAR.err)}
 const D=sarDesk();if(D)await D.arm();let st;
 try{st=await navigator.mediaDevices.getDisplayMedia({video:{width:{ideal:16},height:{ideal:16},frameRate:{ideal:1}},
   audio:{echoCancellation:false,noiseSuppression:false,autoGainControl:false,channelCount:{ideal:2},suppressLocalAudioPlayback:false},
   systemAudio:'include',selfBrowserSurface:'exclude',surfaceSwitching:'exclude'})}
 catch(e){SAR.err=D?'denied':(e&&e.name==='NotAllowedError'?'cancelled':'denied');throw e}
 for(const v of st.getVideoTracks()){try{v.stop()}catch(e){}st.removeTrack(v)}   /* only the sound is kept: the picture is never used */
 const a=st.getAudioTracks()[0];if(!a||a.readyState!=='live'){try{st.getTracks().forEach(x=>x.stop())}catch(e){}SAR.err=D?'no-sound':'no-audio-ticked';throw new Error('computer audio: '+SAR.err)}
 SAR.st=st;a.addEventListener('ended',()=>{if(SAR.st!==st)return;SAR.st=null;if(S.tracks.some(t=>t.arm&&sarOn(t)))toast('Computer audio stopped: the system took the sound away. Arm the track again to go on.')});
 return sarClone()}
/* the plain-words help when the system does not hand over the sound (stage 3: the Mac's permission, Restart, old systems) */
async function sarHelp(){const i=SAR.info||{},e=SAR.err;
 if(e==='old-mac')return askChoice('Computer audio needs macOS 13','This Mac runs macOS '+(i.os||'12 or older')+'. Recording what the computer plays is built into macOS 13 Ventura and newer, so there is nothing to install there. On this Mac it cannot work without an extra driver, which Fortuan does not use.',[{label:'OK',v:1,cls:'pri'}]);
 if(e==='old-app')return toast('Computer audio needs the newest Fortuan app. Update the app, then arm the track again.');
 if(e==='cancelled')return toast('Computer audio was not shared. Arm the track again and pick a screen or tab with “Share audio” ticked.');
 if(e==='no-audio-ticked')return toast('That share had no sound. Arm the track again and tick “Share audio” (or “Share system audio”).');
 const D=sarDesk();
 if(i.platform==='darwin'){for(;;){const v=await askChoice('Let Fortuan hear this computer','macOS asks once. Open System Settings, turn on Fortuan under “Screen & System Audio Recording” (on macOS 13: “Screen Recording”), then restart Fortuan. Only the sound is recorded: the picture is never used. After an app update macOS can ask again.',[{label:'Open System Settings',v:'set',cls:'pri'},{label:'Restart Fortuan',v:'rs'},{label:'Not now',v:null}]);
   if(v==='set'){try{await D.settings()}catch(x){}continue}if(v==='rs'){try{await D.relaunch()}catch(x){}}return}}
 if(i.platform==='win32'){const v=await askChoice('Windows did not hand over the sound','Fortuan records what the default output plays. Check that a speaker or headphone output is on in Sound settings, then arm the track again.',[{label:'Open Sound settings',v:'set',cls:'pri'},{label:'OK',v:null}]);if(v==='set'&&D)try{await D.settings()}catch(x){}return}
 toast('The computer audio could not be opened here ('+(e||'unknown')+').')}
/* the virtual input: getUserMedia with this device id is the loopback, so every path that opens a track's input gets it */
{const md=navigator.mediaDevices;if(md&&md.getUserMedia){const g=md.getUserMedia.bind(md);md.getUserMedia=function(c){try{const d=c&&c.audio&&c.audio.deviceId,id=d&&(d.exact||d.ideal||d);if(id===SAR.ID)return sarOpen()}catch(e){}return g(c)}}}
{const _ic=inCons;inCons=function(){if(SAR.cur){SAR.cur=null;return{audio:{deviceId:{exact:SAR.ID}}}}return _ic.apply(this,arguments)}}   /* used once by the arming below */
/* arming a computer-audio track opens the loopback (lane's own words for the toasts) */
{const _a=armTrack;armTrack=function(t){if(!sarOn(t))return _a.apply(this,arguments);const _t=toast;let fail=false;
 toast=function(m){const s=String(m);if(s.indexOf(t.name+' is armed and listening')===0)return;if(/blocked the audio input/.test(s)){fail=true;return}return _t.apply(this,arguments)};
 SAR.cur=t.arm?null:t;let r;try{r=_a.apply(this,arguments)}catch(e){toast=_t;SAR.cur=null;throw e}
 return Promise.resolve(r).finally(()=>{toast=_t;SAR.cur=null}).then(()=>{if(t.arm&&t._mic){t._micRaw=t._mic;toast(t.name+': ready to record what this computer plays. Press Record, then play the sound (YouTube, a music app…).',{track:t.id})}
  else if(t.arm&&fail){t.arm=false;try{mabTog(t)}catch(e){}try{renderHeaders()}catch(e){}sarHelp()}return r})}}
/* never monitored: no browser monitoring, no 421Thalamus input for these tracks */
{const _w=inWire;inWire=function(t){if(!sarOn(t))return _w.apply(this,arguments);if(t._inN){for(const n of t._inN){try{n.disconnect()}catch(e){}}t._inN=null}if(t._micRaw)t._mic=t._micRaw}}
{const _m=ltMonMode;ltMonMode=function(t){return sarOn(t)?'off':_m.apply(this,arguments)}}
try{const _m=nbMonMode;nbMonMode=function(t){return sarOn(t)?'off':_m.apply(this,arguments)}}catch(e){}
/* arming a computer-audio track never switches the audio devices to the recording set-up (Settings' Listen/Record, task ST-S11) */
try{if(typeof ST11==='object'&&ST11&&ST11.trig){const _g=ST11.trig;ST11.trig=function(t){return sarOn(t)?false:_g.apply(this,arguments)}}}catch(e){}
try{if(typeof ST11==='object'&&ST11&&ST11.reopen){const _r=ST11.reopen;ST11.reopen=async function(){const L=S.tracks.filter(t=>t.arm&&sarOn(t)).map(t=>[t,t._micRaw,t._mic]);for(const[t]of L){t._micRaw=null;t._mic=null}
 try{return await _r.apply(this,arguments)}finally{for(const[t,a,b]of L){t._micRaw=a;t._mic=b}}}}}catch(e){}
/* switching a track's source: an armed track re-opens the new input */
async function sarSet(t,on){if(!t||t.kind!=='audio')return;pushUndo();const was=!!t.arm;if(was){try{(t._micRaw||t._mic)&&(t._micRaw||t._mic).getTracks().forEach(x=>x.stop())}catch(e){}t._mic=t._micRaw=null;t.arm=false}
 if(on)t.sar=1;else delete t.sar;changed(false);try{renderHeaders()}catch(e){}if(was)await armTrack(t);else if(on)toast(t.name+' will record computer audio. Arm it (●) and press Record.',{track:t.id})}
/* one step: a "Computer audio" track (made once), armed, recording; again = Stop */
async function sarQuick(){if(REC.on){$('#bRec').click();return}let t=S.tracks.find(x=>sarOn(x));
 if(!t){pushUndo();t=mkTrack('audio',null,'Computer audio');t.sar=1;S.tracks.push(t);selT=t.id;changed(true)}else{selT=t.id;try{renderHeaders()}catch(e){}}
 if(!t.arm)await armTrack(t);if(t.arm&&t._mic&&!REC.on)recStart()}
/* the song stays quiet while computer audio records (master to silence, put back at Stop; a crash puts it back at the next start) */
function sarQuiet(on){try{if(on){if(SAR.quiet||UI.sarSong===true)return;SAR.quiet={m:S.master};try{localStorage.setItem('fortuan-sar-quiet',JSON.stringify(S.master))}catch(e){}S.master=-60;changed(false);sarQuietWatch();return}
  if(!SAR.quiet)return;S.master=SAR.quiet.m;SAR.quiet=null;clearTimeout(SAR.qt);try{localStorage.removeItem('fortuan-sar-quiet')}catch(e){}changed(false)}catch(e){console.warn('task SAR quiet',e)}}
function sarQuietWatch(){clearTimeout(SAR.qt);SAR.qt=setTimeout(()=>{if(!SAR.quiet)return;if(REC.on||play.on||play.counting||(typeof NBR==='object'&&NBR.on))sarQuietWatch();else sarQuiet(false)},1500)}
try{const q=localStorage.getItem('fortuan-sar-quiet');if(q!==null){localStorage.removeItem('fortuan-sar-quiet');const m=JSON.parse(q);if(typeof m==='number'&&S.master<=-60){S.master=m;changed(false)}}}catch(e){}
{const _rs=recStart;recStart=function(){const go=!REC.on&&S.tracks.some(t=>t.arm&&sarOn(t)&&t._mic);if(go){SAR.snap=new Map(S.tracks.filter(sarOn).map(t=>[t.id,new Set(t.clips.map(c=>c.id))]));sarQuiet(true)}return _rs.apply(this,arguments)}}
{const _rp=recStop;recStop=async function(){const snap=REC.on?SAR.snap:null;if(REC.on)sarQuiet(false);const r=await _rp.apply(this,arguments);SAR.snap=null;if(snap)try{await sarTakes(snap)}catch(e){console.warn('task SAR takes',e)}return r}}
/* after Stop: the new computer-audio clips trimmed, named, and kept in the Sample browser */
const SAR_FLOOR=0.001;   /* -60 dB: below this is silence */
function sarEdges(buf){const n=buf.length,C=[];for(let k=0;k<buf.numberOfChannels;k++)C.push(buf.getChannelData(k));let a=-1,b=-1;
 for(let i=0;i<n&&a<0;i++)for(const d of C)if(d[i]>SAR_FLOOR||d[i]<-SAR_FLOOR){a=i;break}if(a<0)return null;
 for(let i=n-1;i>=a&&b<0;i--)for(const d of C)if(d[i]>SAR_FLOOR||d[i]<-SAR_FLOOR){b=i;break}return{a,b}}
function sarName(){const d=new Date(),p=x=>String(x).padStart(2,'0');return'Computer audio '+p(d.getHours())+':'+p(d.getMinutes())}
async function sarTakes(snap){let n=0,quiet=0;const bp=S.bpm/60;
 for(const t of S.tracks){const had=snap.get(t.id);if(!had)continue;for(const c of t.clips.slice()){if(had.has(c.id)||!c.buf)continue;const B=BUFS.get(c.buf);if(!B||!B.buf)continue;const buf=B.buf,sr=buf.sampleRate,E=sarEdges(buf);
   if(!E){quiet++;t.clips.splice(t.clips.indexOf(c),1);continue}
   c.name=sarName();
   if(!c.ltLoop){const pad=Math.round(sr*.005),a0=Math.max(0,E.a-pad),b0=Math.min(buf.length,E.b+1+pad),o0=c.off||0,e0=o0+c.len,o1=Math.max(o0,a0/sr*bp),e1=Math.min(e0,b0/sr*bp);
    if(e1-o1>1/64){c.start+=o1-o0;c.off=o1;c.len=e1-o1}}
   n++;sarKeep(buf,c).catch(e=>console.warn('task SAR sample',e))}}
 if(n||quiet)changed(true);
 if(quiet&&!n){toast('Nothing came through from the computer: the take was silent and was left out.');if(SAR.info&&SAR.info.platform==='darwin'&&SAR.info.perm!=='granted'){SAR.err='no-sound';sarHelp()}}
 else if(n)toast('Computer audio: '+n+' clip'+(n>1?'s':'')+' trimmed and kept in the Sample browser under Computer recordings.')}
/* a 24-bit WAV of the part the clip plays */
function sarWav(buf,i0,i1){const ch=Math.min(2,buf.numberOfChannels),n=Math.max(0,i1-i0),sr=buf.sampleRate,by=n*ch*3,o=new DataView(new ArrayBuffer(44+by)),C=[];for(let k=0;k<ch;k++)C.push(buf.getChannelData(k));
 const w=(p,s)=>{for(let i=0;i<s.length;i++)o.setUint8(p+i,s.charCodeAt(i))};w(0,'RIFF');o.setUint32(4,36+by,true);w(8,'WAVE');w(12,'fmt ');o.setUint32(16,16,true);o.setUint16(20,1,true);o.setUint16(22,ch,true);o.setUint32(24,sr,true);o.setUint32(28,sr*ch*3,true);o.setUint16(32,ch*3,true);o.setUint16(34,24,true);w(36,'data');o.setUint32(40,by,true);
 let p=44;for(let i=i0;i<i1;i++)for(let k=0;k<ch;k++){let v=Math.max(-1,Math.min(1,C[k][i]));v=Math.round(v*8388607);o.setUint8(p,v&255);o.setUint8(p+1,(v>>8)&255);o.setUint8(p+2,(v>>16)&255);p+=3}
 return new Blob([o.buffer],{type:'audio/wav'})}
async function sarDir(){const r=await navigator.storage.getDirectory();return r.getDirectoryHandle('Computer recordings',{create:true})}
async function sarKeep(buf,c){if(UI.sarLib===false||!navigator.storage||!navigator.storage.getDirectory)return null;const bp=S.bpm/60,sr=buf.sampleRate;
 const i0=Math.max(0,Math.floor((c.off||0)/bp*sr)),i1=Math.min(buf.length,Math.ceil(((c.off||0)+c.len)/bp*sr));if(i1-i0<sr*.02)return null;
 const h=await sarDir(),base=c.name.replace(/:/g,'.');let fn=base+'.wav';for(let i=2;i<999;i++){try{await h.getFileHandle(fn);fn=base+' ('+i+').wav'}catch(x){break}}const fh=await h.getFileHandle(fn,{create:true}),wr=await fh.createWritable();await wr.write(sarWav(buf,i0,i1));await wr.close();
 await ftsbLoad();let d=FTSB.dirs.find(x=>x.id==='sarrec');if(!d){d={id:'sarrec',name:'Computer recordings',n:0,handle:h};FTSB.dirs.push(d)}else d.handle=h;
 const e={k:'sarrec/'+fn,d:'sarrec',p:fn,n:fn,x:'wav'};FTSB.files.push(e);d.n=(d.n||0)+1;await ftsbPut('dirs',[ftsbDirRec(d)]);await ftsbPut('files',[e]);
 try{ftsbRun();ftsbPaint()}catch(x){}SAR.last=e;try{window.dispatchEvent(new CustomEvent('sarkept',{detail:{entry:e,clip:c.id}}))}catch(x){}return e}
/* 421Thalamus records the other armed audio tracks; computer-audio tracks stay with the browser recorder (filter hook in the NB recStart) */
const SAR_HOOKS={on:sarOn,skip:t=>sarOn(t),open:sarOpen,status:sarStatus,help:sarHelp,set:sarSet,quick:sarQuick,edges:sarEdges,wav:sarWav,keep:sarKeep,quiet:sarQuiet,id:SAR.ID,state:SAR};
/* track menu: Record computer audio (audio tracks) */
{const _tm=trackMenu;trackMenu=function(x,y,t){SAR.tm=t;try{return _tm.apply(this,arguments)}finally{SAR.tm=null}}}
{const _om=openMenu;openMenu=function(cx,cy,items){const t=SAR.tm;SAR.tm=null;if(t&&t.kind==='audio'&&UI.sarX!==false&&Array.isArray(items)){const i=items.findIndex(o=>o&&o.label==='Import audio…');
  if(i>=0)items=items.slice(0,i+1).concat([{label:'Record computer audio',sub:'What this computer plays: YouTube, music apps, any sound',check:!!t.sar,ic:SAR_IC,act:()=>sarSet(t,!t.sar)}],items.slice(i+1))}
 return _om.call(this,cx,cy,items)}}
/* the Record button's right-click */
addEventListener('contextmenu',e=>{const b=e.target.closest&&e.target.closest('#bRec');if(!b||UI.sarX===false)return;e.preventDefault();e.stopImmediatePropagation();
 openMenu(e.clientX,e.clientY,[{head:'Record'},{label:REC.on?'Stop recording':'Record computer audio',sub:REC.on?'':'A track that records what this computer plays, armed and recording',ic:SAR_IC,act:()=>sarQuick()},
  {label:'Song plays while recording computer audio',sub:'Off: the song is quiet, so the take holds only the computer\'s sound',check:UI.sarSong===true,act:()=>{UI.sarSong=UI.sarSong===true?false:true;saveUI()}}])},true);
/* the track header shows which tracks record computer audio (static, drawn with the headers) */
{const st=document.createElement('style');st.textContent='.hdr .sarI{display:inline-flex;width:13px;height:13px;margin-right:3px;color:#ff8a80;flex:none;vertical-align:-2px}.hdr .sarI svg{width:13px;height:13px}';document.head.appendChild(st)}
function sarMark(){if(UI.sarX===false)return;for(const t of S.tracks){if(!t.sar||t.kind!=='audio')continue;const h=hdrin.querySelector('.hdr[data-id="'+t.id+'"] .nm');if(h&&!h.previousElementSibling?.classList.contains('sarI'))h.insertAdjacentHTML('beforebegin','<i class="sarI" title="Records computer audio (what this computer plays). Right-click the track to change.">'+SAR_IC+'</i>')}}
{const _rh=renderHeaders;renderHeaders=function(){const r=_rh.apply(this,arguments);try{sarMark()}catch(e){}return r}}
try{sarMark()}catch(e){}
try{SCA.push({id:'rec.computer',g:'transport',l:'Record computer audio',d:'',ic:'M2 3h16v11H2zM7 17h6M10 14v3',run:()=>sarQuick()});SCM.set('rec.computer',SCA[SCA.length-1])}catch(e){}
/* ===== end task SAR ===== */
