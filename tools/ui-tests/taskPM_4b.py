#!/usr/bin/env python3
"""Task PM 4b: the spectra of 421Thalamus's samples (nbMSpec, nbTpSpec) use kept arrays, a window table and sqrt instead of
   hypot. Pins: with a stand-in 421Thalamus feeding the meters, nbMSpec gives exactly the old formula's Float32 dB (same
   analyser state, many ticks, smoothing 0 and .82), the Map strip's spectrum reads the engine and draws while fed, and
   once the feed and playback stop the strip comes to rest (nothing draws).
   python3 tools/ui-tests/taskPM_4b.py [index.html]"""
import sys, os
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
FEED = """window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},
 cmd(c,o){return Promise.resolve(c==='caps'?{ok:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}};
 NBE.on=NBE.ready=true;let g=0;window.__pm4bF=setInterval(()=>{let b='';for(let i=0;i<800;i++,g++){const t=g/48000,l=Math.round((.3*Math.sin(2*Math.PI*110*t)+.05*(Math.random()-.5))*32767),r=Math.round((.25*Math.sin(2*Math.PI*220*t))*32767);
 b+=String.fromCharCode(l&255,(l>>8)&255,r&255,(r>>8)&255)}nbMIn({s:btoa(b),m:[.35,.25,.2,.18,.6],sr:48000,playing:true})},1000/60);1"""
# the old formula (before task PM 4b), run on its own analyser state next to the new one
REF = """(()=>{const ref=(an,c)=>{const n=an.fftSize,re=new Float64Array(n),im=new Float64Array(n),L=NBM.L,R=NBM.R,w=NBM.w;
  for(let i=0;i<n;i++){const k=(w-n+i)&32767,x=c===0?L[k]:c===1?R[k]:(L[k]+R[k])/2,t=i/n;re[i]=x*(.42-.5*Math.cos(2*Math.PI*t)+.08*Math.cos(4*Math.PI*t))}
  nbMFFT(re,im);const h=n/2,tau=an.smoothingTimeConstant;let sm=an._r;if(!sm)sm=an._r=new Float32Array(h);const d=new Float32Array(h);
  for(let k=0;k<h;k++){const m=Math.hypot(re[k],im[k])/n;sm[k]=tau*sm[k]+(1-tau)*m;d[k]=sm[k]>0?20*Math.log10(sm[k]):-Infinity}return d};
  let diff=0,bins=0;const A=[{fftSize:8192,smoothingTimeConstant:.82},{fftSize:8192,smoothingTimeConstant:0},{fftSize:2048,smoothingTimeConstant:.5}];
  for(let t=0;t<12;t++){NBM.tick++;for(const[j,an]of A.entries()){const c=j===2?0:-1,x=nbMSpec(an,{c}),y=ref(an,c);for(let i=0;i<y.length;i++){bins++;if(!Object.is(Math.fround(x[i]),y[i]))diff++}}}
  return[bins,diff]})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pm4bBuf==='function'&&typeof PM4B==='object'"), 'PM 4b exists')
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1500)
    R(FEED); pg.wait_for_timeout(1500)
    ok(R("nbMLive()"), 'the stand-in engine feeds the meters')
    bins, diff = R(REF)
    ok(bins > 50000 and diff == 0, 'nbMSpec = the old formula, bit for bit', [bins, diff])
    ok(R("(()=>{const a=pm4bBuf(1024),b=pm4bBuf(1024);return a===b&&b.im.every(v=>v===0)})()"), 'kept arrays, cleared each call')
    d0 = R("LFMV.t"); t0 = R("NBM.tick"); pg.wait_for_timeout(2500)
    ok(R("NBM.tick") > t0 and R("!!PM4B[8192]"), 'playing: the strip computes the engine spectrum', R("Object.keys(PM4B)"))
    ok(R("LFMV.t") > d0, 'playing: the Map strip draws', R("LFMV.t") - d0)
    R("(()=>{clearInterval(window.__pm4bF);NBE.on=false;if(play.on)document.getElementById('bPlay')?.click();return 1})()")
    pg.wait_for_timeout(30000); d1 = R("PM1B.draws"); pg.wait_for_timeout(2500)
    ok(R("PM1B.draws") == d1, 'stopped: the strip comes to rest', R("PM1B.draws") - d1)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
