/* ===== task PFT (bench B1 1.761, Mac mini M4 4K@240): the parameter poll, style write-skips, the report's 'other' bucket, the frame-cap beat =====
   Switches (all on by default; false = as before): UI.pft (everything), UI.pftPoll, UI.pftAuSig, UI.pftSty, UI.pftRep, UI.pftCap. Counters: PFT_HOOKS.n().
   1 POLL   paTick's value loop (pmScan) read every parameter ~27 times a second (1065 getters in Heavy; 37 ms/s, max 46 ms). The value engine's
            events (VE5, UI.veEvt) already handle every hand move at once, so the loop is only the cross-check for writers that go round the
            registry. Now it is HOT (the whole list every tick, exactly as before) while anything could need it at once: a hand near (pointer,
            wheel, key, controller in the last 1.5 s), a gesture or held edit open, macro / MIDI learn, automation recording armed, Touch/Latch
            holding, an edit since the last tick (changed()), the list just rebuilt, or the events switched off. Otherwise COLD: one eighth of
            the list per tick, round-robin (every parameter still checked about 3.4 times a second). The once-a-second rebuild of the whole
            list (paEnum + its 7 wrappers + the registry sync: the 46 ms worst case) runs every 5 s while no edit came (pmSig still checks the
            structure every tick). paApply walks only the parameters that have an automation lane, not all of them.
   2 AUSIG  lfAuSig hashed every automation point of the song on every arrangement redraw; now only when a point could have changed (an edit,
            a recorded point, another song, a hand near), and at least twice a second.
   3 STYLE  write-skips, same pixels: the clock's grey line was written twice per 16th note by two functions that overwrote each other (plus a
            title and a text measurement each time); #mdHgEx.hidden, #lfhrb's cssText and #hdrclip's class were set again every frame with the
            same value (each one a MutationObserver record for the page's three observers, cssText also a restyle).
   4 REPORT the 'other' part: names are mapped to real parts when the report is written (no cost while recording), with five more parts (light
            engine, parameters and automation, sound graph, controllers, overlays); the frame loop's unnamed pieces get names.
   5 CAP    Latency mode (Strong and up) and Extra light put a second 30/60 gate behind the automatic frame cap; the two beat against each
            other (cap at 48 or 40 fps + a 30 gate = 24 or 20 fps, uneven: liveMax idle 20-22 fps). Now the automatic cap's own step is held
            at the wanted rate, so frames come evenly (30 at 240 Hz), and the step is given back when the mode ends. ===== */
var PFT={ph:0,L:[],chg:-1,own:0,rebChg:-1,hotT:-1e9,aE:null,aSrc:null,aP:null,aN:-1,aT:-1e9,au:{p:null,c:-1,r:-1,g:-1,t:-1e9,h:0},rec:0,capOn:0,capN:0,capN0:0,
  n:{hot:0,cold:0,sliced:0,reb:0,rebSkip:0,autoL:0,auHit:0,auMiss:0,capHold:0}};
function pftOn(k){try{return UI.pft!==false&&(!k||UI['pft'+k]!==false)}catch(e){return false}}
function pftChg(){return VE.chg-PFT.own}
/* is anything waiting on the poll right now? (now = the frame's time stamp, the same clock as AQO.g and performance.now) */
function pftHot(now,d){if(d||!VE5.on||MAC.learn||ML.on||MPDOWN)return true;const t=performance.now();
  if(aqoUser(t)||t-VE5.ht<1500||t-VE5.mt<1500||VE.open.size||VE.pend||TL.a.size)return true;
  if(UI.autoRec)return true;const T=S.tracks;for(let i=0;i<T.length;i++)if(T[i].autoArm)return true;
  return pftChg()!==PFT.chg}
/* the list pmScan's value loop walks this tick: all of it when hot, a rotating eighth when cold */
function pftScanList(E,now,d){if(!PFT||!pftOn('Poll'))return E;let hot=true;try{hot=pftHot(now,d)}catch(e){}PFT.chg=pftChg();
  if(hot){PFT.n.hot++;PFT.hotT=now;return E}
  const L=PFT.L,K=8,n=E.length;let j=0;for(let i=PFT.ph;i<n;i+=K)L[j++]=E[i];L.length=j;PFT.ph=(PFT.ph+1)%K;PFT.n.cold++;PFT.n.sliced+=n-j;return L}
/* how long the built list may be reused: one second as before while edits come in, five when nothing was edited since it was built */
function pftRebMs(now){if(!PFT||!pftOn('Poll'))return 1000;if(pftChg()!==PFT.rebChg||now-PFT.hotT<1500){return 1000}PFT.n.rebSkip++;return 5000}
function pftRebDone(){if(PFT){PFT.rebChg=pftChg();PFT.n.reb++}}
/* paApply: only the parameters with an automation lane, in the list's own order */
function pftAutoList(E,now){const P=PFT,pa=S.pauto;let n=0;for(const k in pa)n++;
  if(P.aSrc!==E||P.aP!==pa||P.aN!==n||now-P.aT>1000||now<P.aT){P.aSrc=E;P.aP=pa;P.aN=n;P.aT=now;const L=[];for(const e of E)if(pa[e.id])L.push(e);P.aE=L;P.n.autoL++}
  return P.aE}
{const _p=paApply;paApply=function(now,E){const c=VE.chg;try{if(!pftOn('Poll')||!E||!S.pauto)return _p.apply(this,arguments);return _p.call(this,now,pftAutoList(E,now))}finally{PFT.own+=VE.chg-c}}}
/* a recorded point changes the lanes without an edit */
{const _r=paRec;paRec=function(){PFT.rec++;return _r.apply(this,arguments)};try{Object.defineProperty(paRec,'name',{value:'paRec'})}catch(e){}}
{const _s=lfAuSig;lfAuSig=function(){const A=PFT.au,t=performance.now();
  if(pftOn('AuSig')&&A.p===S.pauto&&A.c===VE.chg&&A.r===PFT.rec&&A.g===PAREG.size&&t-A.t<500&&t>=A.t&&!MPDOWN&&!aqoUser(t)&&!VE.open.size){PFT.n.auHit++;return A.h}
  A.p=S.pauto;A.c=VE.chg;A.r=PFT.rec;A.g=PAREG.size;A.t=t;PFT.n.auMiss++;return A.h=_s.apply(this,arguments)}}
/* 5 CAP: the automatic cap's step carries the mode's rate */
function pftCapFps(){try{let f=0;if(typeof lvmFps==='function')f=lvmFps()||0;if(typeof xltOn==='function'&&xltOn('Fps'))f=f?Math.min(f,30):30;return f}catch(e){return 0}}
{const _g=pr3DynGate;pr3DynGate=function(now){try{const P=PFT,D=PR3D,f=pftOn('Cap')?pftCapFps():0;let n=0;
    if(f){const hz=FPS.real||FPS.hz||60;n=Math.round(hz/f);if(n<2)n=0/* the screen is not faster than the mode's rate: nothing to hold */}
    if(n){if(!P.capOn){P.capOn=1;P.capN0=D.n}P.capN=n;if(D.n<n){D.n=n;P.n.capHold++}}
    else if(P.capOn){P.capOn=0;P.capN=0;if(P.capN0&&D.n>P.capN0){D.n=P.capN0;D.okT=now}}}catch(e){}
  return _g.apply(this,arguments)};try{Object.defineProperty(pr3DynGate,'name',{value:'pr3DynGate'})}catch(e){}}
/* the cap's slowest allowed step is at least the held one (else its one-second review would put the step back every second) */
{const _b=bmaFloorHz;bmaFloorHz=function(){const v=_b.apply(this,arguments);try{if(PFT.capOn&&PFT.capN>1){const hz=FPS.real||FPS.hz||60;return Math.min(v,hz/PFT.capN)}}catch(e){}return v}}
/* 4 REPORT */
const PFT_PARTS=['light engine','parameters and automation','sound graph','controllers','overlays'];
const PFT_MAP={lspPass:9,lspRoom:9,lspTick:9,paTick:10,modTick:10,mlTick:10,refSync:10,veNbTimer:10,syncGraph:11,sgRun:11,pfbTick:12,p1pPaint:12,veTick:12,ovReach:13,lmPaint:2,
  sseFrame:2,sseTick:2,vizFrame:2,gmcHdFrame:2,cpuFrame:2,fpsTrack:2,gmcMxFrame:5,pr3FastBars:5,mxFit:5,cs2Tick:5,s1MixTick:5,w9PanTick:5,
  lfMvTick:6,lfTk:1,mssOwn:6,uvPRun:3,glfTick:3,dsT1Tick:1,tmFlag:1,locSecs:1,NI_hrAfter:4,drawChain:4,dvRail:4,drawAtom:4,lfFollowPre:0,culRest:0,szStep:0,uvXLine:0};
function pftPartOf(nm,t){if(+t!==8)return +t;const b=String(nm||'').replace(/ \(own animation frame\)$/,'').replace(/^anon: /,'');const p=PFT_MAP[b];return p==null?8:p}
function pftPartName(i){return i<9?LTP_C[i]:PFT_PARTS[i-9]||'?'}
/* report 2: the by-name table and its 'by part' line, written again with the mapped parts */
{const _ps=pr2Sections;pr2Sections=function(rec){const L=_ps.apply(this,arguments);try{if(pftOn('Rep')){
    const a=L.findIndex(l=>/^== WHERE THE PAGE'S SCRIPT TIME GOES, BY NAME/.test(l)),b=a<0?-1:L.findIndex((l,i)=>i>a&&/^  by part: /.test(l));
    if(a>=0&&b>a){const secs=(rec.t1-rec.t0)/1000,nf=Math.max(1,ltpFrames(rec.t0,rec.t1).length),N=[];
      const rows=[...PR2.nm].map(([k,e])=>{const[nm,t]=k.split('\u0001');return{nm,part:pftPartName(pftPartOf(nm,t)),was:+t,ms:e.ms,n:e.n,max:e.max}}).filter(r=>r.ms>0).sort((x,y)=>y.ms-x.ms);
      const tot=rows.reduce((x,r)=>x+r.ms,0);N.push('  all timed script: '+pr2F(tot/secs,1)+' ms a second ('+pr2F(tot/nf,2)+' ms a frame)');
      rows.slice(0,48).forEach(r=>N.push('  '+pr2F(r.ms/secs,1).padStart(7)+' ms/s '+pr2F(r.ms/nf,2).padStart(6)+' ms/fr '+String(r.n).padStart(6)+' calls  max '+pr2F(r.max,1).padStart(5)+' ms  '+(r.part+': ').padEnd(27)+r.nm));
      const by={};for(const r of rows)by[r.part]=(by[r.part]||0)+r.ms;
      N.push('  by part: '+Object.keys(by).sort((x,y)=>by[y]-by[x]).map(k=>k+' '+pr2F(by[k]/secs,1)).join(' · ')+' (ms a second)');
      const un=rows.filter(r=>r.part==='other');N.push('  still unnamed in other: '+pr2F(un.reduce((x,r)=>x+r.ms,0)/secs,1)+' ms a second of '+pr2F(tot/secs,1)+' ('+Math.round(un.reduce((x,r)=>x+r.ms,0)/(tot||1)*100)+' %)');
      L.splice(a+1,b-a,...N)}}}catch(e){L.push('','== PFT report mapping failed: '+e)}return L}}
/* report 1: WHERE THE FRAME GOES, 'other' split by the same map (from the one-second name buckets) */
{const _sc=ltpScreen;ltpScreen=function(t0,t1,hz){const o=_sc.apply(this,arguments);try{const K=o.K,L=o.L;if(pftOn('Rep')&&K&&K.length>=5){
    const a=L.findIndex(l=>/^WHERE THE FRAME GOES/.test(l)),re=/^  (.{20})\s*(-?[\d.]+) ms\s+\d+ %$/;if(a>=0){let b=a+1;const ms=new Float64Array(9+PFT_PARTS.length);
      while(b<L.length&&(re.test(L[b])||/^    other, by name:/.test(L[b]))){const m=re.exec(L[b]);if(m){const i=LTP_C.indexOf(m[1].trim());if(i>=0)ms[i]=+m[2]}b++}
      /* the name buckets are whole seconds, the frames are not: the buckets give the shares, the frames' own 'other' the amount */
      const left=new Map(),mv=new Map();let all=0;for(const B of LTP.o8)if(B.t>=t0-1000&&B.t<=t1)for(const[k,v] of B.m){const p=pftPartOf(k,8);all+=v;if(p===8)left.set(k,(left.get(k)||0)+v);else mv.set(p,(mv.get(p)||0)+v)}
      const sc=all>0?ms[8]/all:0;let moved=0;for(const[p,v] of mv){ms[p]+=v*sc;moved+=v*sc}for(const[k,v] of left)left.set(k,v*sc);ms[8]=Math.max(0,ms[8]-moved);const tot=ms.reduce((x,y)=>x+y,0)||1,N=[];
      [...ms.keys()].filter(i=>i<9||ms[i]>=.005).sort((x,y)=>ms[y]-ms[x]).forEach(i=>{N.push('  '+pftPartName(i).padEnd(26)+ltpF(ms[i],2).padStart(6)+' ms  '+String(Math.round(ms[i]/tot*100)).padStart(3)+' %');
        if(i===8){const top=[...left].sort((x,y)=>y[1]-x[1]).filter(x=>x[1]>=.005).slice(0,8);if(top.length)N.push('    other, by name: '+top.map(([k,v])=>k+' '+ltpF(v,2)).join(' · '))}});
      L.splice(a+1,b-a-1,...N)}}}catch(e){}return o}}
/* the look behind the Performance stop (Optimised uses the stop's own saved glass settings, which differ per computer) */
{const _s=ltpSet;ltpSet=function(){let s=_s.apply(this,arguments);try{if(pftOn('Rep')){const f=UI.fx||{};s+=' · look blur '+f.blur+', lens '+(f.refr?'on':'off')+', edge light '+(f.edge?'on':'off')+', animations '+(f.anim?'on':'off')}}catch(e){}return s}}
/* the frame loop's unnamed pieces, each under its name (two clock reads a call; the same wrapper as task LT H15) */
setTimeout(()=>{if(!pftOn('Rep'))return;
  try{if(typeof gmcHdFrame==='function')gmcHdFrame=ltpWN(gmcHdFrame,8,'gmcHdFrame')}catch(e){}
  try{if(typeof gmcMxFrame==='function')gmcMxFrame=ltpWN(gmcMxFrame,8,'gmcMxFrame')}catch(e){}
  try{if(typeof pr3FastBars==='function')pr3FastBars=ltpWN(pr3FastBars,8,'pr3FastBars')}catch(e){}
  try{if(typeof culRest==='function')culRest=ltpWN(culRest,8,'culRest')}catch(e){}
  try{if(typeof lfFollowPre==='function')lfFollowPre=ltpWN(lfFollowPre,8,'lfFollowPre')}catch(e){}
  try{if(typeof locSecs==='function')locSecs=ltpWN(locSecs,8,'locSecs')}catch(e){}
  try{if(typeof mlTick==='function')mlTick=ltpWN(mlTick,8,'mlTick')}catch(e){}
  try{if(typeof mssOwn==='function')mssOwn=ltpWN(mssOwn,8,'mssOwn')}catch(e){}
  try{if(typeof pinLeave==='function')pinLeave=ltpWN(pinLeave,8,'pinLeave')}catch(e){}
  try{if(typeof lfT1Fade==='function')lfT1Fade=ltpWN(lfT1Fade,8,'lfT1Fade')}catch(e){}
},80);
window.PFT_HOOKS={st:PFT,on:pftOn,n:()=>Object.assign({E:(PM1.E||[]).length,autoE:(PFT.aE||[]).length,capOn:PFT.capOn,capN:PFT.capN,step:PR3D.n},PFT.n),part:pftPartOf};
/* ===== end of task PFT ===== */
