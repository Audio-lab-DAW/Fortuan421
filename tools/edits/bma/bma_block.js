/* ===== task BMA (14 Dec 2026, Ilja: "the lightest mode ... should be able to run [on my ~10-year-old MacBook Pro] ... everything should work as
   fluently as possible"). Benchmark B1 1.455, MacBook Pro 2017 (i7-7700HQ, Radeon Pro 555, 1680x1050 at 2x, zoom 1.25) against the Mac mini M4:
   - after the first look, 421Thalamus stopped for good ('gave-up') and the web engine played every later look at 101-150 % load with
     dropouts; NBE.failed kept it off until someone pressed Retry (nobody does during a benchmark or a gig).
   - 7.1 million drawn pixels kept the graphics card at 80-118 % of a core in every look (Lightest 9 fps, 52 ms a frame the page cannot see).
   - the automatic frame cap never goes below 60, so on a 60 Hz screen it never caps: a slow Mac tries every refresh and makes 9-13 uneven frames.
   Three levers, all switchable:
   1. 421Thalamus comes back by itself: after it stopped and could not restart, a quiet retry while the song is stopped, after 10 s, 30 s, 1 min,
      2 min and 5 min (UI.bmaNb=false: old behaviour, Retry only). The benchmark starts it before each run too.
   2. Lightest draws at half resolution on a Retina Mac (UI.bmaHalf=false keeps it sharp): from the next start, asked once with Restart now.
      Only your own Lightest choice (not Live mode's temporary one), so Live never asks for a restart.
   3. In Lightest the automatic frame cap may step down to 30 even frames a second when frames keep coming late (UI.bmaLf=false: 60 floor);
      the Visualizer redraws at most 15 times a second there. Meters, playhead and sound are not touched. ===== */
const BMA={n:0,next:0,auto:false,okT:0,asked:false,vz:0,st:null};
/* 1. 421Thalamus back by itself */
function bmaNbOk(){try{return UI.bmaNb!==false&&typeof nbN2Nt==='function'&&nbN2Nt()&&typeof nbApi==='function'&&!!nbApi()}catch(e){return false}}
try{const _f=nbN2Fail;nbN2Fail=function(why){const r=_f.apply(this,arguments);try{const w=String(why||'');
  /* only a 421Thalamus that ran and then stopped (not "not in this build" and the like): those can come back */
  if(/stopped|restart|no answer|hung|feeder/i.test(w)){BMA.auto=true;if(!BMA.next)BMA.next=performance.now()+10000}}catch(e){}return r}}catch(e){}
function bmaNbTick(){if(!BMA.auto||!bmaNbOk())return;const now=performance.now();
  if(NBE.on&&NBE.ready){if(!BMA.okT)BMA.okT=now;if(now-BMA.okT>600000){BMA.n=0;BMA.next=0;BMA.auto=false;BMA.okT=0}return}BMA.okT=0;
  if(!NBE.failed||NBE.busy||(typeof play!=='undefined'&&play.on)||now<BMA.next)return;
  if(BMA.n>=5){BMA.auto=false;return}const W=[10,30,60,120,300];BMA.n++;BMA.next=now+W[Math.min(BMA.n,W.length-1)]*1000;
  try{NBN2.quiet=true;Promise.resolve(nbN2Retry()).then(()=>{if(NBE.on)toast('421Thalamus plays again.')}).catch(()=>{})}catch(e){}}
setInterval(()=>{try{bmaNbTick()}catch(e){}},1000);
/* the benchmark measures 421Thalamus, not the web engine: start it before each run */
try{const _b=bmkRun;bmkRun=async function(o){try{if(bmaNbOk()&&!NBE.on&&!NBE.busy){NBE.failed=false;await nbN2Retry();const t0=performance.now();while(!NBE.on&&performance.now()-t0<4000)await new Promise(r=>setTimeout(r,100))}}catch(e){}
  return _b.apply(this,arguments)}}catch(e){}
/* 2. half resolution in Lightest (Retina Mac) */
function bmaHalfWant(){try{return UI.bmaHalf!==false&&!!(UI.pm&&UI.pm.on&&(UI.pm.st|0)===0)}catch(e){return false}}
async function bmaHalfSync(ask){const D=window.audiolabDesktop;if(!D||typeof D.bmaScale!=='function')return;try{
  let st=BMA.st||await D.bmaScale();if(!st||!st.mac)return;const want=bmaHalfWant()&&(devicePixelRatio>=1.5||st.now===1)?1:0;
  if(st.saved!==want)st=await D.bmaScale(want);BMA.st=st;
  if(st.now!==st.saved&&ask&&!BMA.asked){BMA.asked=true;const t=st.saved===1?'Lightest draws at half resolution from the next start: 4 times fewer pixels for the graphics card, text a little softer.':'Full resolution comes back at the next start.';
    try{notify({id:'bma-half',kind:'info',keep:true,text:t,action:{label:'Restart now',run:()=>{try{D.bmaRestart()}catch(e){}}}})}catch(e){toast(t)}}}catch(e){}}
try{const _p=pmApply;pmApply=function(){const w0=bmaHalfWant(),r=_p.apply(this,arguments);try{if(bmaHalfWant()!==w0||BMA.st){BMA.asked=false;bmaHalfSync(true)}}catch(e){}return r}}catch(e){}
setTimeout(()=>{bmaHalfSync(true)},3000);
function bmaHalfToggle(){UI.bmaHalf=UI.bmaHalf===false;saveUI();BMA.asked=false;bmaHalfSync(true);toast(UI.bmaHalf===false?'Lightest keeps full resolution.':'Lightest draws at half resolution on a Retina screen (from the next start).')}
setTimeout(()=>{try{if(typeof SCA==='undefined'||typeof SCM==='undefined'||SCM.has('bma.half'))return;
  SCA.push({id:'bma.half',g:'view',l:'Lightest: half resolution on or off',d:'4 times fewer pixels on a Retina Mac in Lightest (used from the next start)',ic:'M4 4h12v12H4zM4 10h12',run:bmaHalfToggle});SCM.set('bma.half',SCA[SCA.length-1])}catch(e){}},0);
/* 3. Lightest on a slow computer: 30 even frames rather than 9-13 uneven ones; the Visualizer at most 15 a second */
function bmaFloorHz(){try{return UI.bmaLf!==false&&pmEff()===0?30:60}catch(e){return 60}}
try{const _v=vizFrame;vizFrame=function(now){try{if(UI.bmaLf!==false&&pmEff()===0&&typeof now==='number'&&now-BMA.vz<62){VZ.raf=requestAnimationFrame(vizFrame);return}BMA.vz=now}catch(e){}return _v.apply(this,arguments)};try{Object.defineProperty(vizFrame,'name',{value:'vizFrame'})}catch(e){}}catch(e){}
/* ===== end of task BMA ===== */
