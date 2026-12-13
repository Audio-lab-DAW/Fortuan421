#!/usr/bin/env python3
"""Task PCV 5 (Ilja, 13 Dec 2026: "improve the report system if that's necessary, related to CPU"). Four new sections in the in-app
performance report (page only, no new app build needed). Run again safely.
- FREEZES AND WHAT CAME JUST BEFORE: every frame over 100 ms with the action of yours in the 1.5 s before it (the 1.286 report had
  stalls but the browser's long-frame record named no script in this app).
- SLOW CLICKS AND KEYS: time from a press/click/key until the page was free again (a MessageChannel task after the event), over 50 ms.
- OFFLINE RENDERS: every OfflineAudioContext render (the loudness map, wave pictures, render ahead ...): when, how much audio, how long,
  and which functions started it. The 1.286 trace showed ~60 % of a core in offline renders while playing, with no way to tell whose.
- SOUND PROBLEMS WITH TIMES: the seconds in which dropouts, late notes or 421Thalamus overloads went up, next to what you did.
Cost while not recording: one MessageChannel post per press/click/key, one clock read per offline render. UI.pcvRep=false = off."""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
ANCHOR = "{const _ps=pr2Sections;pr2Sections=function(){const L=_ps.apply(this,arguments);try{L.push(...pcuMemLines())}catch(e){L.push('','== MEMORY HOLDERS failed: '+e)}return L}}\n"
BLOCK = r"""/* ===== task PCV 5 (13 Dec): report sections for CPU work: freezes with the action before them, slow clicks/keys, offline renders
   with who started them, sound problems with times (tools/perf/pcv/pcv_report.py). UI.pcvRep=false = none of it. ===== */
const PCVR={inp:[],off:[],ch:null,q:[]};
try{if(UI.pcvRep!==false){
  /* slow presses: from the event until a task after it runs (the app's handlers of that event and what they started synchronously) */
  PCVR.ch=new MessageChannel();PCVR.ch.port1.onmessage=()=>{const n=performance.now(),e=PCVR.q.shift();if(!e)return;e.d=n-e.t;if(e.d>=50){PCVR.inp.push(e);if(PCVR.inp.length>400)PCVR.inp.splice(0,100)}};
  for(const ty of['pointerdown','pointerup','click','dblclick','contextmenu','keydown'])addEventListener(ty,ev=>{if(PCVR.q.length>20)PCVR.q.length=0;let tg='';try{tg=ltpName(ev.target)}catch(x){}PCVR.q.push({t:performance.now(),ty:ty==='keydown'?'key '+(ev.key||''):ty,tg});PCVR.ch.port2.postMessage(0)},{capture:true,passive:true});
  /* offline renders: the browser's own startRendering, timed, with the first app functions of the call stack */
  let p=window.OfflineAudioContext&&window.OfflineAudioContext.prototype,base=null;while(p){if(Object.prototype.hasOwnProperty.call(p,'startRendering'))base=p;p=Object.getPrototypeOf(p)}
  if(base){const nat=base.startRendering;base.startRendering=function(){const t=performance.now(),len=this.length,sr=this.sampleRate;let who='';
      try{who=(new Error().stack||'').split('\n').slice(2).map(l=>{const m=/at (?:async )?([\w$.]+)/.exec(l);return m?m[1]:''}).filter(x=>x&&!/startRendering|^Object\.|^Promise/.test(x)).slice(0,4).join(' < ')}catch(x){}
      const r=nat.apply(this,arguments);const e={t,sec:len/sr,sr,ms:0,who:who||'?'};PCVR.off.push(e);if(PCVR.off.length>600)PCVR.off.splice(0,200);
      try{r.then(()=>{e.ms=performance.now()-t},()=>{e.ms=performance.now()-t;e.err=1})}catch(x){}return r}}}}catch(e){console.error('task PCV 5',e)}
{const _smp=pr2Sample;pr2Sample=function(){const r=_smp.apply(this,arguments);try{const o=PR2.sm[PR2.sm.length-1];if(o){o.xd=CPU.drop;o.xl=CPU.late;o.xo=(typeof NBE==='object'&&NBE.st)?(+NBE.st.overloads||0):null}}catch(e){}return r}}
function pcvRepLines(rec){if(UI.pcvRep===false||!rec)return[];const t0=rec.t0,t1=rec.t1,L=[],at=t=>((t-t0)/1000).toFixed(2)+' s',log=rec.log||[];
 const before=t=>{let a=null;for(const x of log){if(x.t<=t&&x.t>t-1500)a=x}return a?' · '+((t-a.t)/1000).toFixed(2)+' s after: '+a.s:''};
 /* freezes */
 L.push('','== FREEZES AND WHAT CAME JUST BEFORE (frames over 100 ms; the action of yours in the 1.5 s before; task PCV 5)');
 try{const K=ltpFrames(t0,t1).filter(k=>LTP.I[k]>100);if(!K.length)L.push('  none');
  K.slice().sort((a,b)=>LTP.I[b]-LTP.I[a]).slice(0,15).sort((a,b)=>(LTP.T[a]-LTP.I[a])-(LTP.T[b]-LTP.I[b])).forEach(k=>{const st=LTP.T[k]-LTP.I[k];L.push('  at '+at(st)+': '+Math.round(LTP.I[k])+' ms (scripts '+pr2F(LTP.J[k],0)+', style/paint '+pr2F(LTP.R[k],0)+')'+before(st+20))});
  if(K.length>15)L.push('  ... '+K.length+' frames over 100 ms in all')}catch(e){L.push('  failed: '+e)}
 /* slow presses */
 const IN=PCVR.inp.filter(e=>e.t>=t0&&e.t<=t1);L.push('','== SLOW CLICKS AND KEYS (from the press until the page was free again, 50 ms or more)');
 if(!IN.length)L.push('  none');else{const G=new Map();for(const e of IN){const k=e.ty+' on '+(e.tg||'?');let x=G.get(k);if(!x){x={n:0,s:0,mx:0,t:0};G.set(k,x)}x.n++;x.s+=e.d;if(e.d>x.mx){x.mx=e.d;x.t=e.t}}
  [...G].sort((a,b)=>b[1].mx-a[1].mx).slice(0,15).forEach(([k,x])=>L.push('  '+pr2F(x.mx,0).padStart(5)+' ms worst · '+x.n+'× · avg '+pr2F(x.s/x.n,0)+' ms · '+k.slice(0,90)+' (worst at '+at(x.t)+')'))}
 /* offline renders */
 const OF=PCVR.off.filter(e=>e.t>=t0-10000&&e.t<=t1);L.push('','== OFFLINE RENDERS (OfflineAudioContext: loudness map, wave pictures, render ahead, exports ...; they run on their own audio thread and cost CPU)');
 if(!OF.length)L.push('  none');else{const sm=(a,k)=>a.reduce((x,e)=>x+(e[k]||0),0);L.push('  '+OF.length+' renders · '+pr2F(sm(OF,'sec'),1)+' s of audio · '+pr2F(sm(OF,'ms')/1000,1)+' s of wall time (≈ '+pr2F(sm(OF,'ms')/((t1-t0)/100),0)+' % of one core)');
  const G=new Map();for(const e of OF){let x=G.get(e.who);if(!x){x={n:0,ms:0,sec:0}; G.set(e.who,x)}x.n++;x.ms+=e.ms;x.sec+=e.sec}
  L.push('  by who started them (wall ms, renders, audio seconds):');[...G].sort((a,b)=>b[1].ms-a[1].ms).slice(0,10).forEach(([k,x])=>L.push('  '+pr2F(x.ms,0).padStart(7)+' ms  ×'+String(x.n).padEnd(4)+pr2F(x.sec,1).padStart(6)+' s  '+k));
  L.push('  the 8 longest:');OF.slice().sort((a,b)=>b.ms-a.ms).slice(0,8).sort((a,b)=>a.t-b.t).forEach(e=>L.push('    at '+at(e.t)+': '+pr2F(e.ms,0)+' ms for '+pr2F(e.sec,1)+' s at '+e.sr+' Hz · '+e.who+before(e.t+20)))}
 /* sound problems */
 L.push('','== SOUND PROBLEMS WITH TIMES (seconds in which dropouts, late notes or 421Thalamus overloads went up)');
 try{const SM=PR2.sm.filter(x=>x.t>=t0-1000&&x.t<=t1+1000);let n=0;for(let i=1;i<SM.length;i++){const a=SM[i-1],b=SM[i],w=[];
    if(b.xd>a.xd)w.push('dropouts +'+(b.xd-a.xd));if(b.xl>a.xl)w.push('late notes +'+(b.xl-a.xl));if(b.xo!=null&&a.xo!=null&&b.xo>a.xo)w.push('421Thalamus overloads +'+(b.xo-a.xo)+' (read every 2 s)');
    if(w.length){n++;if(n<=20)L.push('  at '+at(b.t)+': '+w.join(', ')+before(b.t))}}
  if(!n)L.push('  none')}catch(e){L.push('  failed: '+e)}
 return L}
{const _ps=pr2Sections;pr2Sections=function(rec){const L=_ps.apply(this,arguments);try{L.push(...pcvRepLines(rec))}catch(e){L.push('','== PCV 5 sections failed: '+e)}return L}}
/* ===== end of task PCV 5 ===== */
"""
if 'task PCV 5 (13 Dec)' not in s:
    assert s.count(ANCHOR) == 1
    s = s.replace(ANCHOR, ANCHOR + BLOCK)
open(P, 'w', encoding='utf-8').write(s); print('pcv report ok')
