/* ===== task PR2 (Ilja, 7 Dec 2026: "make the report longer than 15 seconds ... a lot of detail of exactly what is going on inside the
   application, the CPU, the GPU"): the performance report, version 2. Inserted by tools/perf/pr2/pr2_edit.py; the H14 report (lane J,
   task LT H14/H15) stays as it is and gets these sections after it. Best practice it follows (Chrome's Long Animation Frames and Event
   Timing APIs, Electron's contentTracing and getAppMetrics):
   - a recording of a chosen length (15, 30, 60 or 120 s; 60 by default, kept in UI.ltpSec);
   - where each frame's script time goes BY NAME for every part (glass, light engine, meters, canvases, mixer...), not only 'other';
   - long animation frames (over 50 ms) with the scripts in them and the style and layout they forced (layout thrash);
   - input delay per kind of event (pointer, key, wheel): waiting, handling, and until the screen showed it;
   - per second: frames, page heap, and in the desktop app the CPU of each process (page, GPU process, audio) and their memory;
   - the graphics card as Chromium uses it (hardware acceleration on or off per feature);
   - which effects are on (glass level, sharp copy, page copies, light engine, running animations, canvas memory, layers that cost);
   - in the desktop app (from the next app build) a Chromium trace of the same seconds (open it in ui.perfetto.dev or Chrome's Performance
     panel: every thread, the GPU process, JS samples) and the report saved as a file, both in Downloads/Fortuan performance reports.
   Cost when not recording: two small observers (long frames, slow events) and one name write per timed call; while recording, one
   performance.now() pair per timed call (as H14) plus a one-second sampler. Names and numbers only. ===== */
const PR2={sec:60,on:false,t0:0,nm:new Map(),loaf:[],evt:[],sm:[],smIv:0,gpu:null,trace:false,traceFile:'',file:'',pend:0,fx0:null};
try{const v=+(UI.ltpSec);if([15,30,60,120].includes(v))PR2.sec=v}catch(e){}
LTP.recMs=PR2.sec*1000;
function pr2SetSec(v){v=+v;if(![15,30,60,120].includes(v))return;PR2.sec=v;LTP.recMs=v*1000;try{UI.ltpSec=v;saveUI()}catch(e){}pr2Labels()}
function pr2Labels(){if(LTP.rec||PR2.pend)return;for(const id of['ltpRec','ufpRec']){const b=document.getElementById(id);if(b)b.textContent='Record '+PR2.sec+' seconds'}}
/* every timed part gets a name (H14 named only 'other'); time is exclusive (a nested part is not counted again in the one around it) */
ltpW=function(f,cat,name){if(typeof f!=='function'||f.__ltp)return f;const g=typeof cat==='function'?function(){ltpIn(cat.apply(this,arguments));ltpNm(name);try{return f.apply(this,arguments)}finally{ltpOut()}}:function(){ltpIn(cat);ltpNm(name);try{return f.apply(this,arguments)}finally{ltpOut()}};
 g.__ltp=f;LTP.wrapped.push(name);return g};
ltpGlassR=function(g){if(g&&typeof g.render==='function'&&!g.render.__ltp){const r=g.render;const w=function(){ltpIn(3);ltpNm('glass engine draw (WebGL)');try{return r.apply(this,arguments)}finally{ltpOut()}};w.__ltp=r;g.render=w}};
function pr2Nm(t,nm,d){const k=(nm||'(unnamed)')+'\u0001'+t;let e=PR2.nm.get(k);if(!e){e={ms:0,n:0,max:0};PR2.nm.set(k,e)}e.ms+=d;if(d>e.max)e.max=d}
{const _in=ltpIn,_out=ltpOut;
 ltpIn=function(c){if(PR2.on&&LTP.sp>0){const i=Math.min(LTP.sp-1,39);pr2Nm(LTP.st[i],LTP.ns[i],performance.now()-LTP.ts)}return _in.apply(this,arguments)};
 ltpOut=function(){if(PR2.on&&LTP.sp>0){const i=Math.min(LTP.sp-1,39),nm=LTP.ns[i];const d=performance.now()-LTP.ts;pr2Nm(LTP.st[i],nm,d);const k=(nm||'(unnamed)')+'\u0001'+LTP.st[i];PR2.nm.get(k).n++}return _out.apply(this,arguments)}}
/* long animation frames (Chrome 123+): kept always (a ring), with their scripts and forced style and layout */
try{if((PerformanceObserver.supportedEntryTypes||[]).includes('long-animation-frame'))new PerformanceObserver(l=>{for(const e of l.getEntries()){
  const sc=(e.scripts||[]).map(s=>({k:(s.invokerType||'script')+' · '+(s.sourceFunctionName||s.invoker||'?').slice(0,60),d:s.duration,f:s.forcedStyleAndLayoutDuration||0,p:s.pauseDuration||0,pos:s.sourceCharPosition}));
  PR2.loaf.push({t:e.startTime,d:e.duration,b:e.blockingDuration||0,rs:e.renderStart?e.startTime+e.duration-e.renderStart:0,sl:e.styleAndLayoutStart?e.startTime+e.duration-e.styleAndLayoutStart:0,sc});
  if(PR2.loaf.length>(PR2.on?4000:200))PR2.loaf.splice(0,PR2.loaf.length-(PR2.on?4000:200))}}).observe({type:'long-animation-frame',buffered:false})}catch(e){}
/* slow input (Event Timing): every event that took 16 ms or more from the press to the next picture */
try{if((PerformanceObserver.supportedEntryTypes||[]).includes('event'))new PerformanceObserver(l=>{for(const e of l.getEntries()){
  PR2.evt.push({t:e.startTime,n:e.name,d:e.duration,w:Math.max(0,e.processingStart-e.startTime),h:Math.max(0,e.processingEnd-e.processingStart),p:Math.max(0,e.startTime+e.duration-e.processingEnd),tg:(()=>{try{return e.target?ltpName(e.target):''}catch(x){return''}})()});
  if(PR2.evt.length>(PR2.on?3000:200))PR2.evt.splice(0,PR2.evt.length-(PR2.on?3000:200))}}).observe({type:'event',durationThreshold:16,buffered:false})}catch(e){}
/* the one-second sampler (only while recording) */
function pr2Sample(){const n=performance.now(),o={t:n};try{const m=performance.memory;if(m)o.heap=m.usedJSHeapSize/1048576}catch(e){}
 try{o.el=document.getElementsByTagName('*').length}catch(e){}
 try{o.anim=document.getAnimations().filter(a=>a.playState==='running').length}catch(e){}
 try{o.play=!!play.on}catch(e){}
 PR2.sm.push(o);const D=window.audiolabDesktop;if(D&&D.metrics)D.metrics().then(x=>{o.mt=x},()=>{})}
/* the graphics card as Chromium sees it (desktop app, next build), and WebGL's own name for it (any browser) */
function pr2Gl(){try{const c=document.createElement('canvas'),g=c.getContext('webgl2')||c.getContext('webgl');if(!g)return'no WebGL';const x=g.getExtension('WEBGL_debug_renderer_info');
 const r=String(g.getParameter(x?x.UNMASKED_RENDERER_WEBGL:g.RENDERER));const tq=!!(g.getExtension('EXT_disjoint_timer_query_webgl2')||g.getExtension('EXT_disjoint_timer_query'));try{const l=g.getExtension('WEBGL_lose_context');if(l)l.loseContext()}catch(e){}return r+(tq?' · GPU timer queries available':'')}catch(e){return'?'}}
/* which effects are on, and what the page holds that costs the graphics card */
function pr2Fx(){const L=[],T=(k,v)=>L.push('  '+k.padEnd(26)+v);
 try{T('glass level',gleLevel()+(GLE.g&&GLE.on?' · docked engine on':' · docked engine off')+(GLE.fail?' (failed: '+GLE.fail+')':''))}catch(e){}
 try{const vis=GLF.L.filter(l=>l&&l.vis).length;T('floating glass',GLF.L.length+' layers made, '+vis+' drawing now, '+(GLF.items||[]).length+' glass windows/menus seen, mode '+GLF.mode+(GLF.fail?' (failed: '+GLF.fail+')':''))}catch(e){}
 try{const flats=GLF.L.reduce((a,l)=>a+(l&&l.flats?l.flats.size:0),0);T('glass copies',flats+' canvas copies (flats) in the floating layers · '+((GLF.disp||[]).length)+' displays under glass · '+((GLF.dock||[]).length)+' docked panels')}catch(e){}
 try{T('page copies (UVP)',(UVP.on?'on':'off')+' · scale '+UVP.s+' · '+UVP.T.length+' copies kept'+(UVP.T.length?' ('+UVP.T.filter(t=>t.cv).length+' with a canvas)':''))}catch(e){}
 try{T('devices glass (DVG)',DVG.g?'on, level '+DVG.lv+', '+DVG.faces.size+' faces, '+DVG.flats.size+' flats':'off')}catch(e){}
 try{const R=document.querySelectorAll('.lspL');let n=0,sh=0;for(const r of R){n+=r.childElementCount;sh+=r.querySelectorAll('.lspR,.lspS,.lspG,.lspF,.lspP').length}T('light engine',R.length+' rooms · '+n+' light elements ('+sh+' pools, highlights, grain)')}catch(e){}
 try{const A=document.getAnimations(),run=A.filter(a=>a.playState==='running'),by=new Map();for(const a of run){let k='?';try{const t=a.effect&&a.effect.target;k=(a.animationName||a.transitionProperty||a.constructor.name)+' on '+(t?(t.id?'#'+t.id:t.tagName.toLowerCase()+(t.classList&&t.classList[0]?'.'+t.classList[0]:'')):'?')}catch(e){}by.set(k,(by.get(k)||0)+1)}
  T('running animations',run.length+(run.length?': '+[...by].sort((a,b)=>b[1]-a[1]).slice(0,6).map(([k,v])=>k+(v>1?' ×'+v:'')).join(', '):''))}catch(e){}
 try{let n=0,sh=0,px=0,shPx=0,gl=0;for(const c of document.getElementsByTagName('canvas')){n++;const a=c.width*c.height;px+=a;if(c.getClientRects().length){sh++;shPx+=a}if(c.classList.contains('glfCv')||c.id==='glassCv'||c.classList.contains('dvgCv'))gl++}
  T('canvases',n+' ('+sh+' shown, '+gl+' glass) · '+Math.round(px*4/1048576)+' MB of pixels ('+Math.round(shPx*4/1048576)+' MB shown)')}catch(e){}
 try{const t0=performance.now();let bf=0,fl=0,bs=0,wc=0,an=0,n=0;for(const el of document.body.getElementsByTagName('*')){if(!el.getClientRects().length)continue;n++;const c=getComputedStyle(el);
   if(c.backdropFilter&&c.backdropFilter!=='none')bf++;if(c.filter&&c.filter!=='none')fl++;if(c.boxShadow&&c.boxShadow!=='none')bs++;if(c.willChange&&c.willChange!=='auto')wc++;if(c.animationName&&c.animationName!=='none')an++}
  T('costly styles (shown)',n+' elements shown · backdrop-filter '+bf+' · filter '+fl+' · box-shadow '+bs+' · will-change '+wc+' · CSS animation '+an+' (counted in '+Math.round(performance.now()-t0)+' ms)')}catch(e){}
 try{const B=document.body.classList;T('page switches',(['fxstill','pxex','prfull','lite'].filter(k=>B.contains(k)).join(', ')||'none')+' · zoom '+(typeof ZOOM!=='undefined'?ZOOM:1))}catch(e){}
 try{T('open windows',['mixWin','set','ufPerf','prw','ovw','lufsPop'].filter(id=>{const e=document.getElementById(id);return e&&!e.hidden&&e.getClientRects().length}).join(', ')||'none')}catch(e){}
 return L}
/* recording: starts with the H14 countdown's end (LTP.rec appears), ends when it goes */
{const _rs=ltpRecStart;ltpRecStart=function(btn){if(LTP.rec||PR2.pend)return;PR2.pend=1;const D=window.audiolabDesktop;PR2.trace=false;PR2.traceFile='';PR2.traceErr='';
  if(D&&D.perf&&D.perf.traceStart&&UI.ltpTrace!==false)D.perf.traceStart().then(ok=>{PR2.trace=ok===true;PR2.traceErr=typeof ok==='string'?ok:''},e=>{PR2.traceErr='ERR: '+e});
  const r=_rs.apply(this,arguments);let seen=false;const w=setInterval(()=>{if(LTP.rec&&!seen){seen=true;PR2.on=true;PR2.t0=LTP.rec.t0;PR2.nm.clear();PR2.sm.length=0;PR2.fx0=null;try{PR2.fx0=pr2Fx()}catch(e){}pr2Sample();PR2.smIv=setInterval(pr2Sample,1000)}
   if(seen&&!LTP.rec)clearInterval(w)},50);return r}}
{const _rep=ltpReport;ltpReport=async function(rec){let txt=await _rep.apply(this,arguments);if(!rec||!PR2.on)return txt;
  PR2.on=false;PR2.pend=0;clearInterval(PR2.smIv);const D=window.audiolabDesktop,stamp=new Date().toISOString().slice(0,19).replace(/[:T]/g,'-'),name='Fortuan perf '+VERSION+' '+stamp;
  if(PR2.trace&&D&&D.perf){try{PR2.traceFile=await D.perf.traceStop(name+' trace')}catch(e){PR2.traceErr='ERR: '+e}if(/^ERR:/.test(PR2.traceFile||'')){PR2.traceErr=PR2.traceFile;PR2.traceFile=''}}
  try{if(D&&D.perf&&D.perf.gpuInfo&&!PR2.gpu)PR2.gpu=await D.perf.gpuInfo()}catch(e){}
  let more=[];try{more=pr2Sections(rec)}catch(e){more=['','== REPORT 2 failed: '+e]}
  txt=txt.replace(/\n\(Numbers come from this computer[^\n]*$/,'')+'\n'+more.join('\n')+'\n\n(Numbers come from this computer. Send the whole file back in the chat'+(PR2.traceFile?', with the trace file next to it':'')+'.)';
  /* task HTR: a recording that should have a trace and has none says so on its very first line */
  try{if(D&&D.perf&&D.perf.traceStart&&UI.ltpTrace!==false&&!PR2.traceFile)txt='!!! NO CHROMIUM TRACE IN THIS RECORDING: '+(PR2.traceErr?String(PR2.traceErr).replace(/^ERR: (not recorded: )?/,''):'it could not start')+' (details under == CHROMIUM TRACE)\n'+txt}catch(e){}
  PR2.file='';try{if(D&&D.perf&&D.perf.save)PR2.file=await D.perf.save(name,txt,false);else pr2Download(name+'.txt',txt)}catch(e){}
  pr2Labels();return txt}}
function pr2Download(fn,txt){try{const u=URL.createObjectURL(new Blob([txt],{type:'text/plain'})),a=document.createElement('a');a.href=u;a.download=fn;document.body.appendChild(a);a.click();setTimeout(()=>{URL.revokeObjectURL(u);a.remove()},8000)}catch(e){}}
const pr2F=(v,d)=>v==null||!isFinite(v)?'–':(+v).toFixed(d==null?1:d);
function pr2Sections(rec){const t0=rec.t0,t1=rec.t1,secs=(t1-t0)/1000,L=[],K=ltpFrames(t0,t1),nf=Math.max(1,K.length);
 L.push('','=== REPORT 2 (task PR2): '+pr2F(secs,0)+' s recorded, '+K.length+' frames');
 /* 1. by name */
 L.push('','== WHERE THE PAGE\'S SCRIPT TIME GOES, BY NAME (exclusive ms a second of recording, ms a frame, calls, slowest call)');
 const rows=[...PR2.nm].map(([k,e])=>{const[nm,t]=k.split('\u0001');return{nm,part:LTP_C[+t]||'?',ms:e.ms,n:e.n,max:e.max}}).filter(r=>r.ms>0).sort((a,b)=>b.ms-a.ms);
 const tot=rows.reduce((a,r)=>a+r.ms,0);L.push('  all timed script: '+pr2F(tot/secs,1)+' ms a second ('+pr2F(tot/nf,2)+' ms a frame)');
 rows.slice(0,40).forEach(r=>L.push('  '+pr2F(r.ms/secs,1).padStart(7)+' ms/s '+pr2F(r.ms/nf,2).padStart(6)+' ms/fr '+String(r.n).padStart(6)+' calls  max '+pr2F(r.max,1).padStart(5)+' ms  '+(r.part+': ').padEnd(21)+r.nm));
 const byPart={};for(const r of rows)byPart[r.part]=(byPart[r.part]||0)+r.ms;
 L.push('  by part: '+Object.keys(byPart).sort((a,b)=>byPart[b]-byPart[a]).map(k=>k+' '+pr2F(byPart[k]/secs,1)).join(' · ')+' (ms a second)');
 /* 2. long animation frames */
 const LF=PR2.loaf.filter(e=>e.t>=t0&&e.t<=t1);L.push('','== LONG ANIMATION FRAMES (the browser\'s own record of every frame over 50 ms)');
 if(!LF.length)L.push('  none'+((PerformanceObserver.supportedEntryTypes||[]).includes('long-animation-frame')?'':' (this browser does not report them)'));
 else{const sum=k=>LF.reduce((a,e)=>a+e[k],0);L.push('  '+LF.length+' long frames = '+pr2F(LF.length/secs,1)+' a second · '+pr2F(sum('d')/secs,0)+' ms a second in them · blocking '+pr2F(sum('b')/secs,0)+' ms/s · rendering part (style, layout, paint) '+pr2F(sum('rs')/secs,0)+' ms/s · style and layout '+pr2F(sum('sl')/secs,0)+' ms/s');
  const S=new Map();for(const e of LF)for(const s of e.sc){let x=S.get(s.k);if(!x){x={d:0,f:0,n:0,max:0};S.set(s.k,x)}x.d+=s.d;x.f+=s.f;x.n++;x.max=Math.max(x.max,s.d)}
  L.push('  scripts inside them (ms a second, of it forced style and layout = layout thrash, times, slowest):');
  [...S].sort((a,b)=>b[1].d-a[1].d).slice(0,20).forEach(([k,x])=>L.push('  '+pr2F(x.d/secs,1).padStart(7)+' ms/s  forced '+pr2F(x.f/secs,1).padStart(5)+'  ×'+String(x.n).padEnd(5)+' max '+pr2F(x.max,0).padStart(4)+' ms  '+k));
  L.push('  the 8 longest:');LF.slice().sort((a,b)=>b.d-a.d).slice(0,8).sort((a,b)=>a.t-b.t).forEach(e=>L.push('    at '+((e.t-t0)/1000).toFixed(2)+' s: '+Math.round(e.d)+' ms (blocking '+Math.round(e.b)+', render '+Math.round(e.rs)+', style/layout '+Math.round(e.sl)+') '+e.sc.slice().sort((a,b)=>b.d-a.d).slice(0,3).map(s=>s.k+' '+Math.round(s.d)+(s.f>1?' (forced '+Math.round(s.f)+')':'')).join(' | ')))}
 /* 3. input */
 const EV=PR2.evt.filter(e=>e.t>=t0&&e.t<=t1);L.push('','== INPUT DELAY (Event Timing: events that took 16 ms or more from the press to the next picture)');
 if(!EV.length)L.push('  none slow (or no input during the recording)');
 else{const G=new Map();for(const e of EV){let x=G.get(e.n);if(!x){x={n:0,d:[],w:0,h:0,p:0,worst:null};G.set(e.n,x)}x.n++;x.d.push(e.d);x.w+=e.w;x.h+=e.h;x.p+=e.p;if(!x.worst||e.d>x.worst.d)x.worst=e}
  [...G].sort((a,b)=>b[1].n-a[1].n).slice(0,10).forEach(([k,x])=>L.push('  '+k.padEnd(14)+String(x.n).padStart(4)+' slow · median '+pr2F(ltpQ(x.d,.5),0)+' ms · worst '+pr2F(x.worst.d,0)+' ms on '+(x.worst.tg||'?')+' · avg waiting '+pr2F(x.w/x.n,0)+' + handling '+pr2F(x.h/x.n,0)+' + to the screen '+pr2F(x.p/x.n,0)+' ms'));
  L.push('  (waiting = the page was busy with something else; handling = the app\'s own code; to the screen = style, layout, paint and the GPU after it)')}
 /* 4. per second */
 const SM=PR2.sm.filter(s=>s.t>=t0-500&&s.t<=t1+500);L.push('','== PER SECOND (fps, worst frame, page scripts, style/paint, unseen, long frames, page heap MB, running animations'+(SM.some(s=>s.mt)?', CPU % of one core: page, GPU process, audio, all':'')+')');
 const pc=(mt,f)=>{if(!mt||!mt.procs)return null;return mt.procs.filter(f).reduce((a,p)=>a+(p.cpu||0),0)};
 const isPage=p=>p.type==='Tab'||p.type==='Renderer',isGpu=p=>p.type==='GPU',isAud=p=>/audio/i.test(p.name||'')||/audio/i.test(p.type||'');
 const cpuRows=[];
 for(let a=t0,i=0;a<t1-200;a+=1000,i++){const KK=K.filter(k=>LTP.T[k]>=a&&LTP.T[k]<a+1000),iv=KK.map(k=>LTP.I[k]);const js=ltpAvg(KK.map(k=>LTP.J[k])),rn=ltpAvg(KK.map(k=>LTP.R[k])),ai=ltpAvg(iv);
  const s=SM.find(x=>x.t>=a+500&&x.t<a+1500)||SM.find(x=>x.t>=a&&x.t<a+1000);const lf=LF.filter(e=>e.t>=a&&e.t<a+1000).length;
  let cp='';if(s&&s.mt&&s.mt.procs){const r=[pc(s.mt,isPage),pc(s.mt,isGpu),pc(s.mt,isAud),pc(s.mt,()=>true)];cpuRows.push(r);cp='  cpu '+r.map(v=>pr2F(v,0).padStart(3)).join('/')}
  L.push('  '+String(i).padStart(4)+' s '+String(KK.length).padStart(4)+' fps  worst '+pr2F(iv.length?Math.max(...iv):0,0).padStart(4)+'  js '+pr2F(js,1).padStart(5)+'  paint '+pr2F(rn,1).padStart(5)+'  unseen '+pr2F(Math.max(0,ai-js-rn),1).padStart(5)+'  long '+String(lf).padStart(2)+'  heap '+(s&&s.heap?pr2F(s.heap,0):'–').padStart(4)+'  anim '+(s&&s.anim!=null?s.anim:'–')+(s&&s.play?'  ▶':'')+cp)}
 if(cpuRows.length){const av=j=>ltpAvg(cpuRows.map(r=>r[j]||0)),mx=j=>Math.max(...cpuRows.map(r=>r[j]||0));
  L.push('  CPU average (max) % of one core: page '+pr2F(av(0),0)+' ('+pr2F(mx(0),0)+') · GPU process '+pr2F(av(1),0)+' ('+pr2F(mx(1),0)+') · audio '+pr2F(av(2),0)+' ('+pr2F(mx(2),0)+') · whole app '+pr2F(av(3),0)+' ('+pr2F(mx(3),0)+')');
  const last=SM.filter(s=>s.mt&&s.mt.procs).pop();if(last)L.push('  processes at the end: '+last.mt.procs.map(p=>(p.type==='Tab'||p.type==='Renderer'?'page':p.type)+(p.name&&p.type!=='GPU'?' ('+String(p.name).slice(0,22)+')':'')+' '+Math.round(p.cpu||0)+'%'+(p.mem?' '+Math.round(p.mem/1024)+' MB':'')+(p.wakeups?' '+Math.round(p.wakeups)+' wakeups/s':'')).join(' · '));
  L.push('  (the "Processes" line in MEMORY above covers only the last second; this table is the whole recording)')}
 const hp=SM.filter(s=>s.heap).map(s=>s.heap);if(hp.length)L.push('  page heap: start '+pr2F(hp[0],0)+' MB · end '+pr2F(hp[hp.length-1],0)+' MB · max '+pr2F(Math.max(...hp),0)+' MB');
 L.push('','== MAP WAVE (the song wave in the Map strip)');L.push('  recordings since the app started: '+PR2W.n+' · longest wait between two: '+pr2F(PR2W.max,0)+' ms · waits longer than the master analysers hold (2048 samples, the old holes): '+PR2W.over+' · own analysers '+(PR2W.a?'on':'off'));
 /* 5. graphics */
 L.push('','== GRAPHICS CARD');L.push('  WebGL: '+pr2Gl());
 if(PR2.gpu){const st=PR2.gpu.status||{};L.push('  Chromium features: '+Object.keys(st).map(k=>k+' '+st[k]).join(' · '));const g=PR2.gpu.gpu;if(g)L.push('  GPU: '+(g.renderer||'?')+(g.devices&&g.devices.length?' · devices '+g.devices.map(d=>(d.name||(d.vendor+':'+d.device))+(d.active?' (active)':'')).join(', '):''))}
 else L.push('  Chromium features: not available (the next desktop app build reports them)');
 /* 6. effects */
 L.push('','== EFFECTS AND WHAT THE PAGE HOLDS (at the end; the start in brackets where it differed)');const F1=pr2Fx(),F0=PR2.fx0||[];
 F1.forEach((l,i)=>{const k=l.slice(0,28),o=F0.find(x=>x.slice(0,28)===k);L.push(l+(o&&o!==l&&!/counted in/.test(l)?'  [start: '+o.slice(28).trim()+']':''))});
 /* 7. trace */
 L.push('','== CHROMIUM TRACE');L.push(PR2.traceFile?'  saved: '+PR2.traceFile+' (open it at ui.perfetto.dev, or in Chrome: DevTools > Performance > Load profile). Send it with this report.':window.audiolabDesktop&&window.audiolabDesktop.perf?(UI.ltpTrace===false?'  not recorded: the trace switch next to Record is off':PR2.traceErr?'  not recorded: '+PR2.traceErr.replace(/^ERR: (not recorded: )?/,'')+(/ERR/.test(PR2.traceErr)&&!PR2.trace?' (it could not start)':''):'  not recorded (it could not start; the next desktop app build says why)'):'  not available here (the next desktop app build records one with the report)');
 if(PR2.file)L.push('  this report is saved as: '+PR2.file);
 /* 8. a first reading */
 L.push('','== FIRST READING (automatic, rough)');const R=[];
 if(cpuRows.length){const g=ltpAvg(cpuRows.map(r=>r[1]||0)),p=ltpAvg(cpuRows.map(r=>r[0]||0));if(g>60)R.push('The GPU process is busy ('+pr2F(g,0)+' % of a core): the glass, blur, layers and canvas copies cost more than the page\'s scripts. Try Settings > Performance with glass at Light or Solid and compare.');if(p>85)R.push('The page process is near one full core ('+pr2F(p,0)+' %): script, style and layout are the limit.')}
 const top=rows.slice(0,3).map(r=>r.nm+' ('+r.part+', '+pr2F(r.ms/secs,0)+' ms/s)');if(top.length)R.push('Heaviest named script work: '+top.join(', ')+'.');
 if(LF.length){const fs=LF.reduce((a,e)=>a+e.sc.reduce((b,s)=>b+s.f,0),0);if(fs/secs>10)R.push('Forced style and layout inside scripts: '+pr2F(fs/secs,0)+' ms a second (a read of a box or style right after a write).')}
 if(!R.length)R.push('Nothing stands out; compare the per-second table with what you did.');R.forEach(x=>L.push('  - '+x));
 return L}
/* the controls: a length menu and a trace switch next to both Record buttons; Save file in the report window */
function pr2Ctl(after){if(!after||after.nextSibling&&after.nextSibling.classList&&after.nextSibling.classList.contains('pr2c'))return;const s=document.createElement('span');s.className='pr2c';s.style.cssText='display:inline-flex;gap:6px;align-items:center';
 const D=window.audiolabDesktop,tr=!!(D&&D.perf&&D.perf.traceStart);
 s.innerHTML='<select aria-label="Recording length" title="How long Record runs">'+[15,30,60,120].map(v=>'<option value="'+v+'"'+(v===PR2.sec?' selected':'')+'>'+v+' s</option>').join('')+'</select>'+(tr?'<label title="Also record a Chromium trace of the same seconds (every thread and the GPU process; a file of 20 to 200 MB, saved next to the report)" style="display:inline-flex;gap:4px;align-items:center;font-size:12px"><input type="checkbox"'+(UI.ltpTrace!==false?' checked':'')+'>Trace</label>':'');
 s.querySelector('select').onchange=e=>{e.stopPropagation();pr2SetSec(e.target.value)};s.querySelector('select').onclick=e=>e.stopPropagation();
 const cb=s.querySelector('input');if(cb){cb.onclick=e=>e.stopPropagation();cb.onchange=e=>{UI.ltpTrace=!!e.target.checked;try{saveUI()}catch(x){}}}
 after.after(s);pr2Labels()}
{const _o=ufpOpen;ufpOpen=function(){const r=_o.apply(this,arguments);try{const f=document.querySelector('#ufPerf #ufpRec');if(f){pr2Ctl(f);f.title='Counts down 3 s, then records the chosen length with a timeline of what you did; the report is saved as a file'}}catch(e){}return r};try{UF_HOOKS.perf.open=ufpOpen}catch(e){}}
{const _p=ltpPop;ltpPop=function(){const r=_p.apply(this,arguments);try{pr2Ctl(document.getElementById('ltpRec'))}catch(e){}return r}}
{const _s=ltpShow;ltpShow=function(txt){const r=_s.apply(this,arguments);try{const d=document.getElementById('ltpDlg');if(d&&!d.querySelector('#pr2Save')){const b=document.createElement('button');b.type='button';b.id='pr2Save';b.textContent='Save file';
  b.onclick=()=>{const t=d.querySelector('textarea').value,D=window.audiolabDesktop,nm='Fortuan perf '+VERSION+' '+new Date().toISOString().slice(0,19).replace(/[:T]/g,'-');
   if(PR2.file&&D&&D.perf&&D.perf.show&&t.includes(PR2.file)){D.perf.show(PR2.file);return}
   if(D&&D.perf&&D.perf.save)D.perf.save(nm,t,true).then(f=>{if(f)b.textContent='Saved';setTimeout(()=>{b.textContent='Save file'},1600)});else pr2Download(nm+'.txt',t)};
  const cp=d.querySelector('#ltpCp');if(cp)cp.before(b)}
  const b=d&&d.querySelector('#pr2Save');if(b)b.textContent=PR2.file&&String(txt).includes(PR2.file)?'Show file':'Save file'}catch(e){}return r}}
/* ===== task PR2, part 2 (Ilja, 7 Dec 2026, 02:23: "the wave on the bottom looks choppy ... when you pause it, it all glues back together"):
   the Map strip's song wave (lfSgRec) took its samples from the master analysers, which hold only 2048 samples (43 ms at 48 kHz). When the
   wave's turn came less often than that (a slow frame; lfMvTick also draws every second frame), the columns in between got no sound and
   stayed flat: holes. The Map now has its own pair of listening-only analysers on the output (16384 samples, 341 ms at 48 kHz; nothing
   is added to the sound) and each recording covers all the time since the last one. 421Thalamus's master samples reach them the same way
   (task NB's analyser path). The report counts the recordings and the longest wait between two. ===== */
const PR2W={ctx:null,a:null,n:0,over:0,max:0,t:0};
function pr2MapTap(){try{if(typeof ctx==='undefined'||!ctx||!outBus||ctx.state==='closed')return null;if(PR2W.ctx===ctx&&PR2W.a)return PR2W.a;
  const sp=ctx.createChannelSplitter(2),L=ctx.createAnalyser(),R=ctx.createAnalyser();L.fftSize=R.fftSize=16384;L.smoothingTimeConstant=R.smoothingTimeConstant=0;
  outBus.connect(sp);sp.connect(L,0);sp.connect(R,1);PR2W.ctx=ctx;PR2W.a=[L,R];return PR2W.a}catch(e){return null}}
{const _r=lfSgRec;lfSgRec=function(L,R,o,use,sr){const T=UI.pr2Wave===false?null:pr2MapTap(),now=performance.now(),gap=PR2W.t?now-PR2W.t:0;PR2W.t=now;
  if(gap>0&&gap<1000){PR2W.n++;if(gap>PR2W.max)PR2W.max=gap;if(gap/1000*sr>2048)PR2W.over++}
  if(!T)return _r.apply(this,arguments);
  const L2=anzTD(T[0],now),R2=anzTD(T[1],now),len=L2.length,u=Math.min(len,Math.max(use,gap>0&&gap<1000?Math.round(sr*gap/1000)+128:use));
  return _r.call(this,L2,R2,len-u,u,sr)}}
window.PR2_HOOKS={st:PR2,wave:PR2W,setSec:pr2SetSec,fx:pr2Fx,sections:pr2Sections};
/* ===== end task PR2 ===== */
