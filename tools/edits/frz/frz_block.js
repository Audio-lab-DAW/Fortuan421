/* ===== task FRZ (15 Dec 2026, Ilja: "the whole app froze again ... the app shouldn't be freezing just in general when users in the
   future are working with the app"). Chrome showed "Page Unresponsive" while moving over the arrangement of an older Fractal v1.1 session;
   after a while it came back. The same saved song, the same version and the same pointer paths did not stall in a headless Chrome nor in a
   fresh tab of Ilja's Chrome, so the culprit could not be named after the fact: nothing in the page recorded where a long stall was spent.
   This block is that recorder, so the next stall names itself:
   1. One PerformanceObserver on Chrome's 'long-animation-frame' entries (no timer, no loop, no drawing; the browser measures the frame and
      hands over the entry when the page is free again). A frame of FRZ.min ms or more (1.5 s) is kept with its scripts: function name,
      what called it (event, frame request, timer, message), position in the page, its own time and its forced style/layout time.
   2. The last FRZ.keep (12) stalls are kept in localStorage 'fortuan-freezes', so they survive the reload that usually follows a freeze.
   3. A stall of FRZ.note ms or more (4 s) shows one quiet note naming the function, at most once a minute.
   4. The performance report gets a "Stalls" line block (newest first), so a report sent after a freeze carries the culprit.
   5. The frame batch (pcuFire) gets a timing hook AO.pcu.tm: a frame callback that runs FRZ.slow ms (400) or more is written down with its
      name, because the browser's own entry can only say "pcuFire" for everything drawn in the batch.
   Costs: zero while frames are short (the browser only reports frames over its own 50 ms floor; the callback returns at once below FRZ.min).
   Switch: UI.frzX=false (no recording, no note). Hooks: window.FRZ_HOOKS (list, clear, last). */
const FRZ={slow:400,cb:[],ids:new Map(),min:1500,note:4000,keep:12,key:'fortuan-freezes',lastNote:0,obs:null,n:0};
function frzLoad(){try{const a=JSON.parse(localStorage.getItem(FRZ.key)||'[]');return Array.isArray(a)?a:[]}catch(e){return[]}}
function frzName(s){const fn=s.sourceFunctionName||'',inv=String(s.invoker||'').replace(/^https?:\/\/[^ ]*/,'').slice(0,60);
  return (fn||'(anonymous)')+(s.sourceCharPosition>=0?'@'+s.sourceCharPosition:'')+(inv?' ← '+inv:'')}
/* the one frame batch (task PCU) runs every frame request inside pcuFire, so the browser's entry only says "pcuFire": the batch's timing hook
   names the callback that ran long (two clock reads per callback; only a slow one is written down) */
function frzCbName(f){let n=f&&f.name||'';if(!n)try{n=String(f).replace(/\s+/g,' ').slice(0,70)}catch(e){n='(frame callback)'}return n}
function frzTm(f,t,id){const o=FRZ.ids.get(id);if(o!==undefined)FRZ.ids.delete(id);if(UI.frzX===false)return f(t);const s=performance.now();
  try{return f(t)}finally{const d=performance.now()-s;if(d>=FRZ.slow){FRZ.cb.push({n:frzCbName(o||f),ms:Math.round(d),at:s});if(FRZ.cb.length>8)FRZ.cb.shift()}}}
try{if(typeof AO==='object'&&AO&&AO.pcu)AO.pcu.tm=frzTm}catch(e){}
/* the timing wrapper (task LTP) hides the callback's name, so the outermost frame request remembers which callback has which number */
{const _r=window.requestAnimationFrame;window.requestAnimationFrame=function(cb){const id=_r.apply(this,arguments);if(typeof cb==='function'&&UI.frzX!==false){if(FRZ.ids.size>4000)FRZ.ids.clear();FRZ.ids.set(id,cb)}return id}}
function frzTake(e){if(UI.frzX===false||!(e.duration>=FRZ.min))return;
  const inb=FRZ.cb.filter(c=>c.at>=e.startTime-1&&c.at<=e.startTime+e.duration).sort((a,b)=>b.ms-a.ms).slice(0,3).map(c=>({f:c.n+' (frame callback)',ms:c.ms,lay:0}));
  const sc=inb.concat((e.scripts||[]).slice().sort((a,b)=>b.duration-a.duration).slice(0,4).map(s=>({f:frzName(s),ms:Math.round(s.duration),lay:Math.round(s.forcedStyleAndLayoutDuration||0)})));
  const r={at:Date.now(),ms:Math.round(e.duration),blk:Math.round(e.blockingDuration||0),lay:Math.round(e.styleAndLayoutStart?e.startTime+e.duration-e.styleAndLayoutStart:0),v:typeof VERSION==='string'?VERSION:'',sc};
  const a=frzLoad();a.unshift(r);a.length=Math.min(a.length,FRZ.keep);try{localStorage.setItem(FRZ.key,JSON.stringify(a))}catch(er){}FRZ.n++;
  console.warn('Fortuan stall: '+(r.ms/1000).toFixed(1)+' s',sc.map(s=>s.f+' '+s.ms+' ms').join(' | '));
  if(r.ms>=FRZ.note&&Date.now()-FRZ.lastNote>60000){FRZ.lastNote=Date.now();
    try{notify({text:'Fortuan was stuck for '+(r.ms/1000).toFixed(1)+' s'+(sc[0]?' (in '+sc[0].f.split(' ← ')[0]+')':'')+'. It was noted in the performance report.'})}catch(er){}}}
function frzStart(){if(FRZ.obs||typeof PerformanceObserver!=='function')return;
  try{if(!(PerformanceObserver.supportedEntryTypes||[]).includes('long-animation-frame'))return;
    FRZ.obs=new PerformanceObserver(l=>{for(const e of l.getEntries())if(e.duration>=FRZ.min)try{frzTake(e)}catch(er){}});
    FRZ.obs.observe({type:'long-animation-frame',buffered:true})}catch(e){FRZ.obs=null}}
function frzText(){const a=frzLoad();if(!a.length)return'';const L=['','Stalls (frames of '+(FRZ.min/1000)+' s or more, newest first):'];
  for(const r of a)L.push('  '+new Date(r.at).toISOString().replace('T',' ').slice(0,19)+'  '+(r.ms/1000).toFixed(1)+' s'+(r.lay?' (style/layout '+r.lay+' ms)':'')+'  v'+r.v+'  '+(r.sc||[]).map(s=>s.f+' '+s.ms+' ms'+(s.lay?' (forced layout '+s.lay+' ms)':'')).join(' | '));
  return L.join('\n')}
{const _u=ufpReportText;ufpReportText=function(){const t=_u.apply(this,arguments);try{const x=frzText();return x?String(t)+'\n'+x:t}catch(e){return t}}}
frzStart();
window.FRZ_HOOKS={st:FRZ,list:frzLoad,clear:()=>{try{localStorage.removeItem(FRZ.key)}catch(e){}},take:frzTake,text:frzText};
/* ===== end of task FRZ ===== */
