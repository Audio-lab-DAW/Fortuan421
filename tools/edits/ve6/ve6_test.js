// for: task VE6
/* task VE6 test body, run in the page by ve6_test.py (AudioLab.run). A fake generic controller with feedback, mapped to a track volume and to
   an effect knob on a track whose panel is not shown; old path (UI.veCtl off) against the tick (on): feedback latency, moves and feedback
   through the parameter id, set-event feedback, idle stop, Push repaint flag, Mackie / Push touch gestures, the poll cross-check while playing. */
async()=>{const out={};const sl=ms=>new Promise(r=>setTimeout(r,ms));const fr=()=>new Promise(r=>requestAnimationFrame(r));
 const sent=[];const gen=CTL.profs.find(p=>p.id==='generic');
 const d={id:'ve6fake',name:'VE6 fake',prof:gen,out:{send:b=>sent.push({t:performance.now(),b:Array.from(b)})}};
 CTL.devs.set(d.id,d);UI.ctlOn=Object.assign({},UI.ctlOn||{},{[d.name]:1});
 const t=S.tracks.find(x=>x.kind!=='master'&&CT.has('hd:'+x.id))||S.tracks[0];
 paEnum();
 let t2=null,F=null,pid=null,key=null;
 for(const x of S.tracks){if(x===t||x.kind==='master')continue;for(const f of x.fx||[]){const pre='f:'+x.id+':'+f.id+':';for(const k of PAREG.keys())if(k.startsWith(pre)){const e=PAREG.get(k);if(e&&e.spec&&e.spec.n&&typeof e.get()==='number'){t2=x;F=f;pid=k;key=k.slice(pre.length);break}}if(pid)break}if(pid)break}
 selT=t.id;renderHeaders();renderFx();await sl(500);
 const target='fx:'+F.id+':'+key;out.pid=pid;out.target=target;out.shown=CT.has(target);
 const m1={id:'mve6a',dev:d.name,type:'cc',ch:0,num:20,target:'hd:'+t.id,min:0,max:1,take:'jump',enc:'abs',fb:true};
 const m2={id:'mve6b',dev:d.name,type:'cc',ch:0,num:21,target,min:0,max:1,take:'jump',enc:'abs',fb:true};
 ctlG().maps.push(m1,m2);ctlDirty();out.fbn=CTL.fbn;
 const E=PAREG.get(pid),pv=()=>E.spec.n(E.get());
 const cc=(n,t0)=>sent.filter(s=>s.b[0]===0xB0&&s.b[1]===n&&s.t>=t0);
 const phase=async(on)=>{UI.veCtl=on;veStat(true);const r={};
   // a: the volume moved by a controller-style set and repaint: feedback goes out, latency of the first message
   let t0=performance.now();for(let i=0;i<10;i++){mcSet('hd:'+t.id,.2+i*.05);await fr()}await sl(150);
   const a=cc(20,t0);r.fbN=a.length;r.fbLast=a.length?a[a.length-1].b[2]:-1;r.fbWant=Math.round(clamp(CT.get('hd:'+t.id).spec.n(CT.get('hd:'+t.id).get()),0,1)*127);r.lat=a.length?a[0].t-t0:-1;
   // a2: one set with nothing else going on: time to the first feedback message
   await sl(200);t0=performance.now();mcSet('hd:'+t.id,.15);await sl(150);{const q=cc(20,t0);r.lat1=q.length?q[0].t-t0:-1}
   // b: the effect knob of the other track (no control on screen) moved by its mapping
   const v0=pv();ctlMove(m2,on?100:20);r.moved=Math.abs(pv()-v0)>1e-3;r.pv=+pv().toFixed(3);
   // c: that parameter set by a program: its feedback
   await sl(120);t0=performance.now();E.set(E.spec.v(.25));await sl(120);const c=cc(21,t0);r.evN=c.length;r.evVal=c.length?c[c.length-1].b[2]:-1;
   // d: idle stops the tick
   await sl(250);const s=veStat().ve6;r.running=s.running;r.s=s;return r};
 out.dflt=veTkOn();out.off=await phase(false);
 out.on=await phase(true);
 // the panel shown and gone again: the mapping keeps working
 UI.veCtl=true;selT=t2.id;renderHeaders();renderFx();await sl(500);out.shownNow=CT.has(target);{const v0=pv();ctlMove(m2,10);out.movedShown=Math.abs(pv()-v0)>1e-3}
 selT=t.id;renderHeaders();renderFx();await sl(500);out.shownAfter=CT.has(target);{const v0=pv();ctlMove(m2,90);out.movedAfter=Math.abs(pv()-v0)>1e-3}
 // the Push repaint after a song change is a flag, not the 60 ms timer
 veStat(true);changed(false);out.p1T=P1.chT;out.p1trig=veStat().ve6.trig.p1;await sl(80);out.p1run=veStat().ve6.run.p1;
 out.ctlEntry=!!(VE_HOOKS.onValue.find(x=>x.k==='ctl')||{}).ve6;out.outer=veStat().ve1.outer;
 // Mackie fader touch: a real gesture
 {MC.tb=0;const dm={id:'ve6mc',name:'VE6 mc',mc:{touch:new Set(),fo:[],off:0}},st=S.tracks[0],p='t:'+st.id+':vol';veStat(true);
  mcTouch(dm,0,true);out.mcOpen=!!(VE_HOOKS.rec(p)&&VE_HOOKS.rec(p).g);mcTouch(dm,0,false);out.mcClosed=!(VE_HOOKS.rec(p)&&VE_HOOKS.rec(p).g);out.mcTb=veStat().ve1.tb}
 // Push encoder touch: the knob row's control
 {const dp={id:'ve6p1',name:'VE6 push',p1:{scales:false,disp:['','','',''],led:new Map(),btn:new Map(),held:new Set(),acc:[]}};p1b(dp).em='vol';p1b(dp).tb=0;
  const want='t:'+S.tracks[0].id+':vol';try{p1gTouch(dp,'e0',true)}catch(e){out.p1err=String(e).slice(0,120)}out.p1Open=!!(VE_HOOKS.rec(want)&&VE_HOOKS.rec(want).g);
  try{p1gTouch(dp,'e0',false)}catch(e){}out.p1Closed=!(VE_HOOKS.rec(want)&&VE_HOOKS.rec(want).g)}
 // playing: the tick keeps running; a write that goes round the registry is found by the poll and its value still goes out
 out.play={};try{veStat(true);await start();await sl(400);const s0=veStat().ve6;out.play.running=s0.running;out.play.ticks=s0.ticks;
   const t0=performance.now();t.vol=t.vol>.5?.3:.7;await sl(300);const s1=veStat().ve6;out.play.miss=s1.pollMiss;out.play.ticks2=s1.ticks;out.play.fb=cc(20,t0).length;stop();await sl(200)}catch(e){out.play.err=String(e).slice(0,160)}
 await sl(300);out.end=veStat().ve6;out.endRunning=out.end.running;
 ctlG().maps=ctlG().maps.filter(m=>m!==m1&&m!==m2);ctlDirty();CTL.devs.delete(d.id);delete UI.veCtl;
 return out}
