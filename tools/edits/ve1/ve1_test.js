/* task VE1 test body, run in the page by ve1_test.py (AudioLab.run). Drags an instrument knob and a track volume with value versus edit
   off and on, a wheel step, a double-click, a controller message, a lost pointer-up, the veSet / veTouch API and the cross-check. */
async()=>{const out={};const sl=ms=>new Promise(r=>setTimeout(r,ms));const fr=()=>new Promise(r=>requestAnimationFrame(r));
 // count real chain runs: wrap mapSchedule (called by the base changed on every real run)
 let chain=0,sg=0;{const m=mapSchedule;mapSchedule=function(){chain++;return m.apply(this,arguments)}}{const g=syncGraph;syncGraph=function(){sg++;return g.apply(this,arguments)}}
 let undoN=0;{const p=pushUndo;pushUndo=function(){undoN++;return p.apply(this,arguments)}}
 const t=S.tracks.find(x=>x.kind!=='master'&&x.fx&&x.fx.some(f=>FXDEF[f.type]&&FXDEF[f.type].p&&f.kOpen!==false))||S.tracks[0];selT=t.id;renderHeaders();renderFx();await sl(800);const F=t.fx.find(f=>FXDEF[f.type]&&FXDEF[f.type].p&&f.kOpen!==false);out.fx=F&&F.type;pmScan(performance.now());
 out.stat0=veStat().ve1;
 const drag=async(sel,dx,dy,steps)=>{const el=document.querySelector(sel);if(!el)return'no '+sel;const r=el.getBoundingClientRect(),x=r.left+r.width/2,y=r.top+r.height/2;
   const ev=(type,X,Y,b)=>el.dispatchEvent(new PointerEvent(type,{bubbles:true,cancelable:true,clientX:X,clientY:Y,button:0,buttons:b,pointerId:1,pointerType:'mouse',isPrimary:true}));
   el.setPointerCapture=()=>{};ev('pointerdown',x,y,1);const fps0=performance.now();let n=0;
   for(let i=1;i<=steps;i++){ev('pointermove',x+dx*i/steps,y+dy*i/steps,1);await fr();n++}
   const mid={chain,sg,val:el.querySelector('output')?el.querySelector('output').textContent:''};const dt=performance.now()-fps0;
   await sl(80);ev('pointerup',x+dx,y+dy,0);await sl(450);return{mid,fps:+(n/dt*1000).toFixed(1),endChain:chain}};
 const run=async(label,sel)=>{chain=0;sg=0;undoN=0;veStat(true);const U0=UNDO.length;const r=await drag(sel,40,-60,40);r.undo=UNDO.length-U0;r.undoCalls=undoN;const s=veStat().ve1;r.ve={held:s.held,pass:s.pass,flush:s.flush,tb:s.tb,te:s.te,late:s.late,by:s.by,noreg:s.noreg,unk:s.unk,err:s.err};out[label]=r};
 const knob='#fxin .kn[data-c^="fx:"]',fader='#hdrin [data-c="hd:'+t.id+'"]';out.kind=CT.get(document.querySelector(knob).dataset.c).kind;
 out.knobCid=(document.querySelector(knob)||{dataset:{}}).dataset.c;out.pid=vePid(out.knobCid);out.hasRec=!!veRec(out.pid);
 UI.veGest=false;await run('knob_off',knob);
 UI.veGest=true;await run('knob_on',knob);
 UI.veGest=false;await run('hdr_off',fader);
 UI.veGest=true;await run('hdr_on',fader);
 // wheel
 UI.veGest=true;chain=0;veStat(true);{const el=document.querySelector(knob);for(let i=0;i<10;i++){el.dispatchEvent(new WheelEvent('wheel',{bubbles:true,cancelable:true,deltaY:-10}));await fr()}out.wheel_mid=chain;await sl(700);const s=veStat().ve1;out.wheel={chain,held:s.held,flush:s.flush,tb:s.tb,te:s.te,by:s.by}}
 // dblclick: one immediate edit
 chain=0;veStat(true);{const el=document.querySelector(knob);el.dispatchEvent(new MouseEvent('dblclick',{bubbles:true}));out.dbl={chain,st:veStat().ve1.by}}
 // programmatic set through PAREG: event, no gesture
 veStat(true);{const e=PAREG.get(out.pid);e.set(e.spec.v(.3));const s=veStat().ve1;out.prog={by:s.by,tb:s.tb}}
 // veSet API
 chain=0;veStat(true);veSet(out.pid,.6,'prog');out.api_prog={chain,by:veStat().ve1.by,v:veRec(out.pid).e.spec.n(veRec(out.pid).e.get())};
 chain=0;veStat(true);veTouch(out.pid,1,'push');for(let i=0;i<5;i++)veSet(out.pid,.5+i*.02,'push');out.api_touch_mid=chain;veTouch(out.pid,0);out.api_touch={chain,s:veStat().ve1.flush};
 // a controller message moving the track volume: timed gesture, one edit 300 ms after the last message
 {const g0=ctlGuard;let k=0;ctlGuard=function(d,data){mcSet('hd:'+t.id,.3+(k++)*.01);return true};chain=0;veStat(true);for(let i=0;i<12;i++){ctlMsg({name:'test'},[0xB0,7,i]);await fr()}out.midi_mid=chain;await sl(800);ctlGuard=g0;const s=veStat().ve1;out.midi={chain,held:s.held,flush:s.flush,tb:s.tb,te:s.te,by:s.by}}
 // pointer-up that never arrives: the watchdog ends the gesture
 {const el=document.querySelector(fader),C=CT.get(el.dataset.c);chain=0;veStat(true);cd={el,C,n0:.5};C.set(C.spec.v(.5));C.set(C.spec.v(.52));out.lost_mid=chain;cd=null;await sl(500);const s=veStat().ve1;out.lost={chain,late:s.late,flush:s.flush,open:s.open}}
 // overhead
 {let t0=performance.now();for(let i=0;i<10;i++)paEnum();out.paEnumMs=(performance.now()-t0)/10;UI.veReg=false;t0=performance.now();for(let i=0;i<10;i++)paEnum();out.paEnumMsOff=(performance.now()-t0)/10;UI.veReg=true;
  t0=performance.now();for(let i=0;i<80;i++)pmScan(performance.now());out.pmScanMs=(performance.now()-t0)/80;UI.veX=false;t0=performance.now();for(let i=0;i<80;i++)pmScan(performance.now());out.pmScanMsNoX=(performance.now()-t0)/80;delete UI.veX;
  const e=PAREG.get('t:'+t.id+':pan');t0=performance.now();for(let i=0;i<20000;i++)e.set(.1);out.setNs=(performance.now()-t0)/20000*1e6;t0=performance.now();for(let i=0;i<20000;i++)e._s0(.1);out.setNs0=(performance.now()-t0)/20000*1e6;t.pan=0}
 await sl(1500);veStat(true);await sl(1200);out.cross=(s=>({miss:s.miss,missEdit:s.missEdit,seen:s.seen,scan:s.scan,missIds:s.missIds,reg:s.reg,outer:s.outer,err:s.err,sync:s.sync}))(veStat().ve1);
 // direct write = miss
 t.vol=t.vol*0.5+0.01;await sl(800);out.cross2=(s=>({miss:s.miss,ids:s.missIds}))(veStat().ve1);
 return out}
