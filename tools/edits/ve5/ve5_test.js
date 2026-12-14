/* task VE5 test body, run in the page by ve5_test.py (AudioLab.run). Touch release at pointer up and at a touch-sensor release, no false
   "automation off" after a click elsewhere, a real drag turns it off at once, Write recording from events with a quiet cross-check, macro learn. */
async()=>{const out={};const sl=ms=>new Promise(r=>setTimeout(r,ms));const fr=()=>new Promise(r=>requestAnimationFrame(r));
 const t=S.tracks.find(x=>x.kind!=='master'&&x.kind!=='audio')||S.tracks[0];selT=t.id;renderHeaders();renderFx();await sl(800);pmScan(performance.now());
 const pid='t:'+t.id+':vol',fader='#hdrin [data-c="hd:'+t.id+'"]';out.pid=pid;out.hasRec=!!veRec(pid);
 const ev=(el,type,X,Y,b)=>el.dispatchEvent(new PointerEvent(type,{bubbles:true,cancelable:true,clientX:X,clientY:Y,button:0,buttons:b,pointerId:1,pointerType:'mouse',isPrimary:true}));
 const drag=async(steps,hold)=>{const el=document.querySelector(fader);if(!el)return null;el.setPointerCapture=()=>{};const r=el.getBoundingClientRect(),x=r.left+r.width/2,y=r.top+r.height/2;
   ev(el,'pointerdown',x,y,1);for(let i=1;i<=steps;i++){ev(el,'pointermove',x+(i%2?30:-30)*i/steps,y-40*i/steps,1);await fr()}if(hold)await sl(hold);return()=>ev(el,'pointerup',x,y,0)};
 const lane=()=>{S.pauto=S.pauto||{};S.pauto[pid]=[{b:0,v:.3},{b:64,v:.7}];if(S.pautoOff)delete S.pautoOff[pid];t.lanes=t.lanes||[];if(!t.lanes.includes('p:'+pid))t.lanes.push('p:'+pid)};
 const stat=()=>veStat().ve5;
 // 0. quiet: what moves on its own (program writers that go round the registry)
 UI.veEvt=true;pmScan(performance.now());veStat(true);await sl(1500);out.quiet=(s=>({prog:s.prog,miss:s.miss,ids:s.progIds}))(stat());
 // 1. false "automation off": click elsewhere, then a writer that goes round the registry moves the automated value within 1.5 s
 for(const on of[false,true]){UI.veEvt=on;pmScan(performance.now());lane();t.autoArm=false;UI.autoRec=false;veStat(true);pmScan(performance.now());
   const bg=document.querySelector('#tr')||document.body;ev(bg,'pointerdown',5,5,1);ev(bg,'pointerup',5,5,0);await sl(300);t.vol=t.vol*.5+.05;await sl(150);pmScan(performance.now());
   out['false_'+(on?'on':'off')]={off:aqoOff(pid),st:on?stat():null}}
 // 2. a real drag on the automated fader turns it off at once (before the loop runs)
 UI.veEvt=true;lane();veStat(true);{const up=await drag(4,0);out.drag_ovr={offMid:aqoOff(pid),st:stat()};up();await sl(400)}
 // 3. Write recording from events, cross-check quiet
 lane();UI.autoMode='write';t.autoArm=true;start();await sl(400);veStat(true);{const n0=S.pauto[pid].length;const up=await drag(20,0);up();await sl(500);stop();await sl(200);const s=stat();out.write={pid,missIds:s.missIds,pts:S.pauto[pid].length-n0,rec:s.rec,sRec:s.sRec,miss:s.miss,hand:s.hand,err:s.err,sSkip:s.sSkip,off:aqoOff(pid)}}
 // 4. Touch: release at pointer up (old: 400 ms after the last move), playing
 const touch=async(on)=>{UI.veEvt=on;pmScan(performance.now());lane();UI.autoMode='touch';t.autoArm=true;start();await sl(500);veStat(true);
   const up=await drag(10,0);const inMid=TL.a.has(pid);await sl(150);const heldStill=TL.a.has(pid);up();const t0=performance.now();let rel=-1;
   for(let i=0;i<60;i++){if(!TL.a.has(pid)){rel=performance.now()-t0;break}await sl(10)}stop();await sl(200);return{inMid,heldStill,relMs:Math.round(rel),st:on?stat():null}};
 out.touch_off=await touch(false);out.touch_on=await touch(true);
 // 5. a touch sensor (Push encoder via veTouch, task VE6): held while touched, released at the touch release
 UI.veEvt=true;lane();UI.autoMode='touch';t.autoArm=true;start();await sl(500);veStat(true);
 {veTouch(pid,1,'push');for(let i=0;i<5;i++){veSet(pid,.4+i*.05,'push');await sl(30)}await sl(600);const heldStill=TL.a.has(pid);veTouch(pid,0);const relNow=!TL.a.has(pid);stop();await sl(200);out.sensor={heldStill,relNow,st:stat()}}
 // 6. macro learn from a drag
 t.autoArm=false;delete S.pauto[pid];veStat(true);
 {t.macro=t.macro||macNew();const it=t.macro.items[0];it.routes=[];MAC.learn={tid:t.id,iid:it.id};pmScan(performance.now());const up=await drag(10,0);up();await sl(300);out.learn={routes:it.routes.map(r=>r.pid),st:stat()};MAC.learn=null}
 // 7. switch off: nothing subscribed
 UI.veEvt=false;pmScan(performance.now());out.offSubs=stat().subs;
 return out}
