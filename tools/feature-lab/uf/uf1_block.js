/* ===== v0.000 (task UF1, lane U, the user 3 Dec 22:51): the Performance screen. A click on the CPU or the latency read-out (the right end of
   the top bar) opens it again (ST16's quick route had sent the latency click to Settings; right-click still opens Settings > Performance).
   Live numbers for both engines (the web engine and 421Brain, the native engine), the heaviest tracks and devices, the screen, memory and
   the recent dropouts with what you did just before; "Copy report" copies one plain-text report made to be pasted into a chat.
   Refreshed twice a second only while the screen is open; nothing is drawn per frame. The dropout watcher reads a few counters once a second.
   UF_HOOKS.costs (FT-F37, lane I's card, and 421Brain once it reports per-node costs): a function returning
   {tracks:[[name,percent]...],devices:[[name,percent]...],src:'...'} replaces the web engine's processor times here and in the report. */
const UFP={el:null,iv:0,acts:[],drops:[],last:null,hist:[],si:null,mt:null,mtAt:0};
window.UF_HOOKS=window.UF_HOOKS||{};
{const st=document.createElement('style');st.id='ufpCss';st.textContent=
 '#ufPerf{position:fixed;z-index:9500;left:50%;top:50%;transform:translate(-50%,-50%);width:min(980px,94vw);max-height:86vh;display:flex;flex-direction:column;gap:10px;padding:14px 16px;box-sizing:border-box;border-radius:12px;'
 +'background:var(--tm-panel,#121216);color:var(--tm-ink,#ececf1);border:var(--lk-hair,1px) solid var(--tm-line,#25252c);box-shadow:0 18px 60px rgba(0,0,0,.5);font-size:var(--fs2,12px);overflow:hidden}'
 +'#ufPerf[hidden]{display:none}#ufPerf .ufph{display:flex;align-items:center;gap:8px;flex-wrap:wrap}#ufPerf .ufph>b{font-size:15px}#ufPerf .ufsp{flex:1}'
 +'#ufPerf .ufpe{font-size:11px;padding:2px 8px;border-radius:9px;border:var(--lk-hair,1px) solid var(--tm-line,#25252c);color:var(--tm-mut,#9f9fab)}#ufPerf .ufpe.nat{color:var(--tm-accent,#4c8dff);border-color:var(--tm-accent,#4c8dff)}'
 +'#ufPerf button{min-height:24px;padding:2px 10px;border-radius:6px}#ufPerf .ufpri{background:var(--tm-accent,#4c8dff);color:#fff;border:0}#ufPerf #ufpX{font-size:16px;padding:0 8px}'
 +'#ufPerf .ufpg{display:grid;grid-template-columns:repeat(auto-fit,minmax(290px,1fr));gap:10px;overflow:auto;min-height:0}'
 +'#ufPerf section{background:var(--tm-panel2,#18181d);border:var(--lk-hair,1px) solid var(--tm-line,#25252c);border-radius:9px;padding:10px 12px;min-width:0}'
 +'#ufPerf h4{margin:0 0 6px;font-size:12.5px}#ufPerf h4 small{font-weight:400;color:var(--tm-mut,#9f9fab);margin-left:6px}'
 +'#ufPerf .ufpk{display:grid;grid-template-columns:auto minmax(0,1fr);gap:3px 10px}#ufPerf .ufpk span{color:var(--tm-mut,#9f9fab);white-space:nowrap}'
 +'#ufPerf .ufpk i,#ufPerf .ufpl i{font-style:normal;text-align:right;font-variant-numeric:tabular-nums;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}#ufPerf i.bad{color:var(--lim-over,#ff6b6b)}'
 +'#ufPerf .ufpbar{display:block;height:6px;border-radius:3px;background:var(--tm-line,#25252c);margin:2px 0 8px;overflow:hidden}#ufPerf .ufpbar u{display:block;height:100%;background:var(--tm-accent,#4c8dff)}'
 +'#ufPerf .ufpbar.warm u{background:var(--lim-warn,#f5c84c)}#ufPerf .ufpbar.hot u{background:var(--lim-over,#ff6b6b)}'
 +'#ufPerf .ufpsp{display:block;width:100%;height:28px;margin-top:6px}#ufPerf .ufpsp polyline{fill:none;stroke:var(--tm-accent,#4c8dff);stroke-width:1.2;vector-effect:non-scaling-stroke}'
 +'#ufPerf .ufpl{margin:0;padding:0 0 0 18px}#ufPerf .ufpl li{display:flex;gap:8px;padding:2px 0;border-bottom:var(--lk-hair,1px) solid var(--tm-line,#25252c)}#ufPerf .ufpl li span{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}'
 +'#ufPerf .ufpdl{margin:0;padding:0;list-style:none;max-height:150px;overflow:auto}#ufPerf .ufpdl li{padding:3px 0;border-bottom:var(--lk-hair,1px) solid var(--tm-line,#25252c)}#ufPerf .ufpdl small,#ufPerf .ufpm,#ufPerf .ufpn{color:var(--tm-mut,#9f9fab)}'
 +'#ufPerf .ufpm{margin:2px 0 6px}#ufPerf .ufpsm{margin-top:8px}#ufPerf a{color:var(--tm-accent,#4c8dff)}';
 document.head.appendChild(st)}
function ufpF(v,d){return v==null||!isFinite(v)?'–':(+v).toFixed(d==null?1:d)}
function ufpNat(){try{return typeof NBE!=='undefined'&&NBE.on?NBE:null}catch(e){return null}}
function ufpNatVer(){try{return NBE.info&&NBE.info.version?String(NBE.info.version).replace(/^alengine /,''):''}catch(e){return ''}}
/* macOS from the kernel release the desktop app reports (darwin 20 = macOS 11 ... darwin 25 = macOS 26) */
function ufpOs(){const s=UFP.si;if(s&&s.os){const m=/^darwin (\d+)\.(\d+)/.exec(s.os);if(m){const k=+m[1];return 'macOS '+(k>=25?26+(k-25):k>=20?(k-9)+'.'+m[2]:'10.'+(k-4))}
  if(/^win32/.test(s.os))return 'Windows '+s.os.replace(/^win32 /,'');return s.os}
 const ua=navigator.userAgent;return /Mac/.test(ua)?'macOS (version not known)':/Windows/.test(ua)?'Windows':'Linux'}
/* the web engine's numbers */
function ufpWeb(){const c=typeof ctx!=='undefined'?ctx:null,sr=c?c.sampleRate:0,rq=c?(c.renderQuantumSize||128):128,blk=sr?rq/sr*1000:0,bl=c&&c.baseLatency?c.baseLatency*1000:0,ol=c&&c.outputLatency?c.outputLatency*1000:0;
 let ur=-1;try{ur=urNow()<0?-1:URS.total}catch(e){}let la=0;try{la=laSec()*1000}catch(e){}
 return{on:!!c,state:c?c.state:'not started',sr,rq,blk,bl,ol,load:CPU.aud,pk:CPU.pk,pkMax:CPU.pkMax||0,worst:CPU.aud==null?null:(CPU.pk||0)*blk,drop:CPU.drop|0,late:CPU.late|0,ur,la,pdc:UI.pdc===false?null:(CPU.pdc||0)*1000,
  buf:bl&&sr?Math.round(bl*sr/1000):0,voices:typeof VOICES!=='undefined'?VOICES.size:0}}
/* 421Brain's numbers (NBE.st, read every 2 s by task NB while the engine is on) */
function ufpN(){const N=ufpNat();if(!N)return null;const s=N.st;if(!s)return{on:true,ver:ufpNatVer(),none:true};const r=+s.rate||0,b=+s.buffer||0,blk=r&&b?b/r*1e6:0,rg=s.ring||{};
 return{on:true,ver:ufpNatVer(),dev:s.device||'?',ex:!!s.exclusive,rate:r,buf:b,blkMs:blk/1000,avg:+s.renderAvgMicroseconds||0,worst:+s.renderWorstMicroseconds||0,
  load:blk?(+s.renderAvgMicroseconds||0)/blk:null,worstLoad:blk?(+s.renderWorstMicroseconds||0)/blk:null,over:+s.overloads||0,empty:+rg.ranEmpty||0,dropped:+rg.droppedTimes||0,
  devMs:r?(+s.deviceLatencyFrames||+s.latencyFrames||0)/r*1000:0,ringMs:r?(+s.ringLatencyFrames||0)/r*1000:0,playing:!!s.playing,nonFinite:s.protect?+s.protect.nonFinite||0:0,clipped:s.protect?+s.protect.clipped||0:0}}
/* the heaviest tracks and devices of the last 10 s (the audio thread's times per processor from task LT H14) */
function ufpCosts(){try{const h=window.UF_HOOKS.costs;if(typeof h==='function'){const r=h();if(r&&(r.tracks||r.devices))return{tracks:r.tracks||[],devices:r.devices||[],src:r.src||'hook'}}}catch(e){}
 const out={tracks:[],devices:[],src:ufpNat()?'web engine (421Thalamus does not report per track yet)':'web engine, audio thread'};
 try{const t1=performance.now(),P=LTP.snd.filter(s=>s.at>=t1-10000);if(!P.length)return out;const span=Math.max(.5,(P[P.length-1].at-(P[0].at-500))/1000),ms={},nm={};
  for(const s of P)for(const id in s.t){ms[id]=(ms[id]||0)+s.t[id];nm[id]=s.n[id]}
  const M=ltpMapIds(),byT={},byD={};for(const id in ms){const n=M.get(+id)||('('+nm[id]+')');const tr=n.includes(' > ')?n.split(' > ')[0]:'(not tied to a track)';byT[tr]=(byT[tr]||0)+ms[id];byD[n]=(byD[n]||0)+ms[id]}
  const top=o=>Object.keys(o).sort((a,b)=>o[b]-o[a]).slice(0,5).map(k=>[k,o[k]/span/10]);out.tracks=top(byT);out.devices=top(byD)}catch(e){}return out}
function ufpScreen(){const o={fps:typeof FPS==='object'?FPS.fps:0,hz:typeof FPS==='object'?(FPS.real||FPS.hz||0):0,ui:CPU.ui||0,med:null,worst:null,js:null};
 try{const n=performance.now(),K=ltpFrames(n-10000,n);if(K.length>4){const iv=K.map(k=>LTP.I[k]).filter(x=>x<1000);o.med=ltpQ(iv,.5);o.worst=Math.max(...iv);o.js=ltpQ(K.map(k=>LTP.J[k]),.5)}}catch(e){}return o}
function ufpMem(){const o={};try{const m=performance.memory;if(m){o.used=m.usedJSHeapSize/1048576;o.tot=m.totalJSHeapSize/1048576;o.lim=m.jsHeapSizeLimit/1048576}}catch(e){}
 try{const p=UFP.mt&&UFP.mt.procs;if(p&&p.length){o.procs=p.map(x=>[x.type==='Tab'||x.type==='Renderer'?'page':x.type,x.cpu])}}catch(e){}return o}
/* what you did: the last few presses and keys, kept always (cheap: one entry per press), shown next to a dropout */
addEventListener('pointerdown',e=>{try{const n=typeof ltpName==='function'?ltpName(e.target):'';if(!n||(e.target.closest&&e.target.closest('#ufPerf')))return;UFP.acts.push([performance.now(),'click '+n]);if(UFP.acts.length>16)UFP.acts.shift()}catch(x){}},{capture:true,passive:true});
addEventListener('keydown',e=>{try{if(e.repeat)return;const tg=e.target,txt=tg&&(tg.isContentEditable||/INPUT|TEXTAREA/.test(tg.tagName||'')&&!/checkbox|radio|range|button/.test(tg.type||''));
  const k=txt&&!e.metaKey&&!e.ctrlKey?'typing':'key '+(e.metaKey?'Cmd+':'')+(e.ctrlKey?'Ctrl+':'')+(e.altKey?'Alt+':'')+(e.key===' '?'Space':String(e.key).length===1?String(e.key).toUpperCase():e.key);
  const l=UFP.acts[UFP.acts.length-1];if(l&&l[1]===k&&performance.now()-l[0]<500)return;UFP.acts.push([performance.now(),k]);if(UFP.acts.length>16)UFP.acts.shift()}catch(x){}},{capture:true,passive:true});
/* the dropout watcher: once a second, compares the counters of both engines */
function ufpWatch(){const w=ufpWeb(),n=ufpN(),now=performance.now(),cur={drop:w.drop,late:w.late,ur:w.ur,over:n&&!n.none?n.over:null,empty:n&&!n.none?n.empty:null,dropped:n&&!n.none?n.dropped:null},L=UFP.last;UFP.last=cur;
 UFP.hist.push([now,w.load,n&&!n.none?n.load:null]);while(UFP.hist.length>120)UFP.hist.shift();
 if(!L)return;const what=[];const d=(k,lab)=>{if(cur[k]!=null&&L[k]!=null&&cur[k]>L[k])what.push(lab+(cur[k]-L[k]>1?' ×'+(cur[k]-L[k]):''))};
 d('drop','web engine dropout');d('late','late note');d('ur','output underrun');d('over','421Thalamus overload');d('empty','421Thalamus ran empty');d('dropped','421Thalamus dropped sound');
 if(!what.length)return;let pl=false;try{pl=!!play.on}catch(e){}
 const before=UFP.acts.filter(a=>a[0]>=now-6000).map(a=>((a[0]-now)/1000).toFixed(1)+' s '+a[1]);
 UFP.drops.push({at:Date.now(),what:what.join(', '),pl,load:w.load,nload:n&&!n.none?n.worstLoad:null,before:before.slice(-4)});while(UFP.drops.length>20)UFP.drops.shift()}
setInterval(()=>{try{ufpWatch()}catch(e){}},1000);
/* the plain-text report: one setup line, the numbers, the 5 heaviest tracks and devices, the recent dropouts */
function ufpReportText(){const w=ufpWeb(),n=ufpN(),sc=ufpScreen(),m=ufpMem(),c=ufpCosts(),D=window.audiolabDesktop,L=[];
 let dev='';try{const o=typeof adCur==='function'?adCur():null;if(o)dev=o.label}catch(e){}if(n&&!n.none)dev=n.dev;
 const eng=n?'421Thalamus '+(n.ver||'?')+' (native)':'web engine (Web Audio)';
 const rate=n&&!n.none?n.rate:w.sr,buf=n&&!n.none?n.buf:w.buf;
 L.push('FORTUAN 4:2:1 PERFORMANCE REPORT · '+new Date().toLocaleString());
 L.push('Setup: Fortuan 4:2:1 '+VERSION+(D?' desktop':' browser')+' · '+eng+' · device '+(dev||'system default')+' · '+(rate?rate/1000+' kHz':'– kHz')+' · buffer '+(buf||'–')+' · '+ufpOs()+(UFP.si&&UFP.si.cpu?' · '+UFP.si.cpu+(UFP.si.cores?' ('+UFP.si.cores+' cores)':''):'')+(UFP.si&&UFP.si.model?' · '+UFP.si.model:''));
 let pl=false;try{pl=!!play.on}catch(e){}L.push('Song: '+S.tracks.length+' tracks · '+(pl?'playing':'stopped')+' · '+w.voices+' voices sounding');
 if(n){if(n.none)L.push('421Thalamus: on, no numbers yet');else{L.push('421Thalamus: load '+ufpF(n.load*100,0)+' % avg, worst block '+ufpF(n.worst/1000,2)+' ms of '+ufpF(n.blkMs,2)+' ms ('+ufpF(n.worstLoad*100,0)+' %) · overloads '+n.over+' · ran empty '+n.empty+' · dropped '+n.dropped+(n.nonFinite?' · bad samples caught '+n.nonFinite:''));
  L.push('421Thalamus latency: device '+ufpF(n.devMs,1)+' ms + ring '+ufpF(n.ringMs,1)+' ms = '+ufpF(n.devMs+n.ringMs,1)+' ms · '+n.rate+' Hz, buffer '+n.buf+' ('+ufpF(n.blkMs,1)+' ms)'+(n.ex?' · exclusive':''))}}
 L.push('Web engine: '+w.state+' · load '+(w.load==null?'not measured':ufpF(w.load*100,0)+' % avg, '+ufpF(w.pk*100,0)+' % peak, highest '+ufpF(w.pkMax*100,0)+' %')+' · worst block '+(w.worst==null?'–':ufpF(w.worst,2)+' of '+ufpF(w.blk,2)+' ms')+' · dropouts '+w.drop+' · late notes '+w.late+' · underruns '+(w.ur<0?'not reported':w.ur));
 L.push('Web latency: buffer '+ufpF(w.bl,1)+' ms + system and device '+ufpF(Math.max(0,w.ol-w.bl),1)+' ms = '+ufpF(Math.max(w.ol,w.bl),1)+' ms · look-ahead '+ufpF(w.la,0)+' ms · delay compensation '+(w.pdc==null?'off':ufpF(w.pdc,1)+' ms'));
 L.push('Screen: '+(sc.fps||'–')+' of '+(sc.hz||'?')+' fps · frame median '+ufpF(sc.med,1)+' ms, worst '+ufpF(sc.worst,0)+' ms (10 s) · scripts median '+ufpF(sc.js,1)+' ms · interface '+ufpF(sc.ui*100,0)+' %');
 L.push('Memory: '+(m.used?Math.round(m.used)+' MB of '+Math.round(m.tot)+' MB page heap':'not reported')+(m.procs?' · processes '+m.procs.map(p=>p[0]+' '+Math.round(p[1])+'%').join(', '):''));
 L.push('Heaviest tracks ('+c.src+', % of real time):');if(!c.tracks.length)L.push('  none measured yet (play the song for a few seconds)');c.tracks.forEach((t,i)=>L.push('  '+(i+1)+'. '+ufpF(t[1],2)+' %  '+t[0]));
 L.push('Heaviest devices:');if(!c.devices.length)L.push('  none measured yet');c.devices.forEach((t,i)=>L.push('  '+(i+1)+'. '+ufpF(t[1],2)+' %  '+t[0]));
 L.push('Recent dropouts ('+UFP.drops.length+'):');if(!UFP.drops.length)L.push('  none since the app started');
 UFP.drops.slice(-8).forEach(x=>L.push('  '+new Date(x.at).toLocaleTimeString()+' '+x.what+' · '+(x.pl?'playing':'stopped')+' · load '+ufpF((x.load||0)*100,0)+' %'+(x.nload!=null?', 421Thalamus worst '+ufpF(x.nload*100,0)+' %':'')+(x.before.length?' · before: '+x.before.join('; '):' · nothing pressed in the 6 s before')));
 return L.join('\n')}
/* ---- the screen ---- */
function ufpBuild(){let d=document.getElementById('ufPerf');if(d)return d;d=document.createElement('div');d.id='ufPerf';d.className='lg';d.setAttribute('role','dialog');d.setAttribute('aria-label','Performance');d.hidden=true;
 d.innerHTML='<div class="ufph"><b>Performance</b><span id="ufpEng" class="ufpe"></span><span class="ufsp"></span><button type="button" id="ufpCopy" class="ufpri" title="One plain-text report: the setup, the numbers, the 5 heaviest tracks and devices and the recent dropouts. Paste it into the chat.">Copy report</button><button type="button" id="ufpFull" title="The long report of the last 10 seconds (where each frame goes, every processor)">Full report…</button><button type="button" id="ufpRec" title="Counts down 3 s, then records 15 s with a timeline of what you did">Record 15 seconds</button><button type="button" id="ufpSet" title="Settings › Performance (performance mode, frame limit, what each effect costs)">Settings…</button><button type="button" id="ufpX" aria-label="Close">×</button></div>'
  +'<div class="ufpg"><section id="ufpA"></section><section id="ufpB"></section><section id="ufpC"></section><section id="ufpD"></section><section id="ufpE"></section><section id="ufpF"></section></div><small class="ufpn">Names and numbers only: no audio, no file contents, nothing you typed.</small>';
 document.body.appendChild(d);
 d.querySelector('#ufpX').onclick=()=>ufpClose();
 d.querySelector('#ufpCopy').onclick=e=>{const b=e.currentTarget,t=ufpReportText();UFP.lastReport=t;const done=()=>{b.textContent='Copied';setTimeout(()=>{b.textContent='Copy report'},1600)};
  const fb=()=>{const ta=document.createElement('textarea');ta.value=t;ta.style.cssText='position:fixed;left:-9999px';document.body.appendChild(ta);ta.select();try{document.execCommand('copy');done()}catch(x){}ta.remove()};
  try{navigator.clipboard.writeText(t).then(done,fb)}catch(x){fb()}};
 d.querySelector('#ufpFull').onclick=()=>{try{ltpReport(null).then(ltpShow)}catch(e){}};
 d.querySelector('#ufpRec').onclick=e=>{try{ltpRecStart(e.currentTarget)}catch(x){}};
 d.querySelector('#ufpSet').onclick=()=>{ufpClose();try{ST16.go('cpuR')}catch(e){try{openSettings()}catch(x){}}};
 d.addEventListener('click',e=>{const a=e.target.closest&&e.target.closest('[data-ufgo]');if(a){e.preventDefault();ufpClose();try{ST16.go(a.dataset.ufgo)}catch(x){}}});
 d.addEventListener('keydown',e=>{if(e.key==='Escape'){e.stopPropagation();ufpClose()}});
 UFP.el=d;return d}
function ufpRow(k,v,cls,tip){return '<span'+(tip?' title="'+esc(tip)+'"':'')+'>'+k+'</span><i'+(cls?' class="'+cls+'"':'')+'>'+v+'</i>'}
function ufpBar(p){const v=p==null?0:Math.max(0,Math.min(1,p));return '<b class="ufpbar'+(v>.85?' hot':v>.6?' warm':'')+'"><u style="width:'+Math.round(v*100)+'%"></u></b>'}
function ufpSpark(k){const H=UFP.hist.slice(-60);if(H.length<2)return '';const w=180,h=28,pts=H.map((x,i)=>x[k]==null?null:[i/(H.length-1)*w,h-Math.min(1,x[k])*h]).filter(Boolean);if(pts.length<2)return '';
 return '<svg class="ufpsp" viewBox="0 0 '+w+' '+h+'" preserveAspectRatio="none" aria-hidden="true"><polyline points="'+pts.map(p=>p[0].toFixed(1)+','+p[1].toFixed(1)).join(' ')+'"/></svg>'}
function ufpFill(){const d=UFP.el;if(!d||d.hidden)return;const w=ufpWeb(),n=ufpN(),sc=ufpScreen(),m=ufpMem(),c=ufpCosts();
 const E=d.querySelector('#ufpEng');const et=n?'421Thalamus'+(n.ver?' '+n.ver:'')+' plays':'web engine plays';if(E.textContent!==et)E.textContent=et;E.classList.toggle('nat',!!n);
 const put=(id,h)=>{const s=d.querySelector(id);if(s&&s._h!==h){s._h=h;s.innerHTML=h}};
 let a='<h4>421Thalamus <small>native engine</small></h4>';
 if(!n)a+='<p class="ufpm">Off: the web engine plays. Turn it on in Settings › Audio.</p><a href="#" data-ufgo="lat">Audio settings…</a>';
 else if(n.none)a+='<p class="ufpm">On, waiting for its first numbers (every 2 s).</p>';
 else a+=ufpBar(n.load)+'<div class="ufpk">'+ufpRow('Audio thread',ufpF(n.load*100,0)+' % avg')+ufpRow('Worst block',ufpF(n.worst/1000,2)+' ms · '+ufpF(n.worstLoad*100,0)+' %',n.worstLoad>.85?'bad':'','The slowest block since the engine started, against the time one block may take')
  +ufpRow('Overloads',n.over,n.over?'bad':'')+ufpRow('Ran empty',n.empty,n.empty?'bad':'','The ring between the page and the engine ran out of sound')+ufpRow('Dropped',n.dropped,n.dropped?'bad':'')
  +ufpRow('Device',esc(n.dev)+(n.ex?' · exclusive':''))+ufpRow('Rate · buffer',n.rate/1000+' kHz · '+n.buf+' ('+ufpF(n.blkMs,1)+' ms)')
  +ufpRow('Latency',ufpF(n.devMs,1)+' + '+ufpF(n.ringMs,1)+' = <b>'+ufpF(n.devMs+n.ringMs,1)+' ms</b>','','The device part (buffer, device, safety) plus the ring between the page and 421Thalamus')+'</div>'+ufpSpark(2);
 put('#ufpA',a);
 put('#ufpB','<h4>Web engine <small>'+esc(w.state)+(n?' · feeds 421Thalamus':'')+'</small></h4>'+ufpBar(w.load)+'<div class="ufpk">'
  +ufpRow('Audio thread',w.load==null?'not measured':ufpF(w.load*100,0)+' % avg · '+ufpF(w.pk*100,0)+' % peak')+ufpRow('Highest peak',ufpF(w.pkMax*100,0)+' %',w.pkMax>.9?'bad':'')
  +ufpRow('Worst block',w.worst==null?'–':ufpF(w.worst,2)+' of '+ufpF(w.blk,2)+' ms')+ufpRow('Dropouts',w.drop,w.drop?'bad':'')+ufpRow('Late notes',w.late,w.late?'bad':'')+ufpRow('Underruns',w.ur<0?'not reported':w.ur,w.ur>0?'bad':'')
  +ufpRow('Buffer',(w.buf||'–')+' samples · blocks '+w.rq)+ufpRow('Latency',ufpF(w.bl,1)+' + '+ufpF(Math.max(0,w.ol-w.bl),1)+' = <b>'+ufpF(Math.max(w.ol,w.bl),1)+' ms</b>','','The engine buffer plus what the system and the device add')
  +ufpRow('Look-ahead · PDC',ufpF(w.la,0)+' ms · '+(w.pdc==null?'off':ufpF(w.pdc,1)+' ms'))+'</div>'+ufpSpark(1)+'<button type="button" id="ufpRst" class="ufpsm">Reset counters</button>');
 const lst=(arr)=>arr.length?'<ol class="ufpl">'+arr.map(t=>'<li><span>'+esc(t[0])+'</span><i>'+ufpF(t[1],2)+' %</i></li>').join('')+'</ol>':'<p class="ufpm">Nothing measured yet: play the song for a few seconds.</p>';
 put('#ufpC','<h4>Heaviest tracks <small>'+esc(c.src)+'</small></h4>'+lst(c.tracks));
 put('#ufpD','<h4>Heaviest devices <small>last 10 s</small></h4>'+lst(c.devices));
 put('#ufpE','<h4>Screen and memory</h4><div class="ufpk">'+ufpRow('Frames',(sc.fps||'–')+' of '+(sc.hz||'?')+' fps')+ufpRow('Frame time','median '+ufpF(sc.med,1)+' ms · worst '+ufpF(sc.worst,0)+' ms',sc.worst>50?'bad':'','The last 10 seconds')
  +ufpRow('Page scripts','median '+ufpF(sc.js,1)+' ms a frame')+ufpRow('Interface',ufpF(sc.ui*100,0)+' %')+ufpRow('Memory',m.used?Math.round(m.used)+' MB of '+Math.round(m.tot)+' MB':'not reported')
  +(m.procs?ufpRow('Processes',m.procs.slice(0,4).map(p=>esc(p[0])+' '+Math.round(p[1])+'%').join(' · ')):'')+'</div>');
 put('#ufpF','<h4>Recent dropouts <small>'+UFP.drops.length+'</small></h4>'+(UFP.drops.length?'<ul class="ufpdl">'+UFP.drops.slice(-6).reverse().map(x=>'<li><b>'+new Date(x.at).toLocaleTimeString()+'</b> '+esc(x.what)+' · '+(x.pl?'playing':'stopped')+(x.before.length?'<br><small>before: '+esc(x.before.join('; '))+'</small>':'')+'</li>').join('')+'</ul>':'<p class="ufpm">None since the app started.</p>'));
 const r=d.querySelector('#ufpRst');if(r&&!r.onclick)r.onclick=()=>{CPU.drop=CPU.late=0;CPU.dropT=CPU.lateT=-9;CPU.pkMax=0;UFP.drops.length=0;UFP.last=null;ufpFill()}}
function ufpOpen(){const d=ufpBuild();try{const p=document.getElementById('cpuPop');if(p)p.hidden=true}catch(e){}d.hidden=false;ufpFill();clearInterval(UFP.iv);UFP.iv=setInterval(()=>{if(document.hidden)return;ufpFill();
  const D=window.audiolabDesktop;if(D&&D.metrics&&performance.now()-UFP.mtAt>2000){UFP.mtAt=performance.now();D.metrics().then(x=>{UFP.mt=x}).catch(()=>{})}},500);
 const D=window.audiolabDesktop;if(D&&D.sysInfo&&!UFP.si)D.sysInfo().then(x=>{UFP.si=x}).catch(()=>{});try{d.querySelector('#ufpCopy').focus({preventScroll:true})}catch(e){}}
function ufpClose(){const d=UFP.el;if(d)d.hidden=true;clearInterval(UFP.iv);UFP.iv=0}
function ufpToggle(){const d=UFP.el;if(d&&!d.hidden)ufpClose();else ufpOpen()}
/* a click on the CPU or latency read-out: before the document's capture handlers (ST16 sent the latency click to Settings) */
addEventListener('click',e=>{const t=e.target;if(!t||!t.closest||e.button!==0)return;const b=t.closest('#cpu');if(!b)return;e.stopImmediatePropagation();e.preventDefault();ufpToggle()},true);
window.UF_HOOKS.perf={open:ufpOpen,close:ufpClose,report:ufpReportText,costs:ufpCosts,drops:UFP.drops};
try{if(typeof SCA!=='undefined'&&typeof SCM!=='undefined'&&!SCM.has('view.performance')){SCA.push({id:'view.performance',g:'view',l:'Performance…',d:'live CPU of both engines, the heaviest tracks, dropouts, Copy report',ic:'M3 17l4-6 4 3 6-9',run:()=>ufpOpen()});SCM.set('view.performance',SCA[SCA.length-1])}}catch(e){}
/* ===== end of task UF1 ===== */
