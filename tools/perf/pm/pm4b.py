#!/usr/bin/env python3
"""Task PM 4b: the spectrum 421Thalamus's samples feed (nbMSpec: the master; nbTpSpec: analysis taps) costs less a tick.
Re-runnable edit of index.html with asserted anchors.  python3 tools/perf/pm/pm4b.py [index.html]
While 421Thalamus plays, the web engine rests and every analyser of the master (the Map strip's spectrum, the Visualizer,
the master's displays) computes its 8192-point spectrum in JavaScript each engine tick. Per call it allocated two (three)
new 64 KB arrays, evaluated the Blackman window with two cosines per sample and took Math.hypot per bin. Now:
- the window comes from a table per size (pm4bBuf; the same expression, so the same doubles) and the work arrays are kept;
- |X| is Math.sqrt(re*re+im*im) instead of Math.hypot (V8's hypot is slow; the dB values stored as Float32 matched in
  every case of pm4b_bench.js, 2 x 10^7 random bins and the real spectra).
The FFT itself, the smoothing and the dB formula are unchanged."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag, n=1):
    global s
    if new in s and old not in s: print(tag, 'already applied'); return
    assert s.count(old) == n, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')

rep("function nbMSpec(an,s){const n=an.fftSize;if(an._nbFt===NBM.tick&&an._nbFd&&an._nbFd.length===n/2)return an._nbFd;\n"
    "  const re=new Float64Array(n),im=new Float64Array(n),L=NBM.L,R=NBM.R,w=NBM.w;\n"
    "  for(let i=0;i<n;i++){const k=(w-n+i)&32767,x=s.c===0?L[k]:s.c===1?R[k]:(L[k]+R[k])/2,t=i/n;re[i]=x*(.42-.5*Math.cos(2*Math.PI*t)+.08*Math.cos(4*Math.PI*t))}",
    "function nbMSpec(an,s){const n=an.fftSize;if(an._nbFt===NBM.tick&&an._nbFd&&an._nbFd.length===n/2)return an._nbFd;\n"
    "  const B=pm4bBuf(n),re=B.re,im=B.im,W=B.w,L=NBM.L,R=NBM.R,w=NBM.w;/* task PM 4b: kept arrays, window table */\n"
    "  for(let i=0;i<n;i++){const k=(w-n+i)&32767,x=s.c===0?L[k]:s.c===1?R[k]:(L[k]+R[k])/2;re[i]=x*W[i]}",
    'PM4B nbMSpec')
rep("const re=new Float64Array(n),im=new Float64Array(n),x=new Float32Array(n);nbTpTD(an,s,x);for(let i=0;i<n;i++){const t=i/n;re[i]=x[i]*(.42-.5*Math.cos(2*Math.PI*t)+.08*Math.cos(4*Math.PI*t))}",
    "const B=pm4bBuf(n),re=B.re,im=B.im,x=B.x,W=B.w;nbTpTD(an,s,x);for(let i=0;i<n;i++)re[i]=x[i]*W[i];/* task PM 4b */",
    'PM4B nbTpSpec')
rep("for(let k=0;k<h;k++){const m=Math.hypot(re[k],im[k])/n;",
    "for(let k=0;k<h;k++){const a=re[k],b=im[k],m=Math.sqrt(a*a+b*b)/n;",
    'PM4B magnitude', n=2)
HELP = ("/* ===== task PM 4b (lane PM): work arrays and the Blackman window per FFT size, for the spectra of 421Thalamus's samples\n"
  "   (nbMSpec, nbTpSpec; tools/perf/pm/pm4b.py). The window is the same expression as before, kept; im is cleared each call. ===== */\n"
  "const PM4B={};\n"
  "function pm4bBuf(n){let B=PM4B[n];if(!B){const w=new Float64Array(n);for(let i=0;i<n;i++){const t=i/n;w[i]=.42-.5*Math.cos(2*Math.PI*t)+.08*Math.cos(4*Math.PI*t)}\n"
  "  B=PM4B[n]={re:new Float64Array(n),im:new Float64Array(n),x:new Float32Array(n),w}}else B.im.fill(0);return B}\n"
  "/* ===== end of task PM 4b ===== */\n")
ANCH = "/* the spectrum of the master's samples as an AnalyserNode computes it"
if 'function pm4bBuf(' in s: print('PM4B helper already applied')
else:
    assert s.count(ANCH) == 1; i = s.index(ANCH); s = s[:i] + HELP + s[i:]; print('PM4B helper applied')
open(F, 'w', encoding='utf-8').write(s)
