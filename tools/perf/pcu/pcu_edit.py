#!/usr/bin/env python3
"""Task PCU (Ilja, 10 Dec 2026: the preview sits at ~90% CPU). Small edits to index.html; run again safely (each edit is skipped when done).
1. One screen-frame request for all frame loops: the page's 7+ endless loops (frame, lfMvTick, s1Loop, pr3FrLoop, pr3AnStep, pr4Loop, the
   glass loop ...) each asked the browser for the next frame on their own. On the Mac the browser's own requestAnimationFrame showed
   88 ms/s in the 1.033 trace (each request ~0.16 ms). Now the activity gate (AO) asks once a frame and runs every callback in the same
   order, with the same timestamp, in one browser callback. UI.pcuRaf=false = old (one browser request per callback).
2. Slow glow patterns step less often while the song is stopped (see below). UI.pcuAn=false = old.
3. Measuring callbacks (Push focus box, light engine pass, clock line fade) run first in the frame (pcuFirst). UI.pcuFirst=false = old."""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
def rep(old, new, done=None):
    global s
    if new in s or (done and done in s): return
    assert s.count(old) == 1, (old[:80], s.count(old)); s = s.replace(old, new)
OLD_RAF = "W.requestAnimationFrame=function(f){if(A.gate){const id=--A.qn;A.q.set(id,f);return id}let id;id=nraf(function(t){if(A.gate){A.q.set(id,f);return}f(t)});return id};\n W.cancelAnimationFrame=function(id){if(A.q.delete(id))return;"
NEW_RAF = ("/* task PCU: one browser frame request for all callbacks (B.m = next frame's list, B.c = the list running now; ids from 2^30 up so they never meet the browser's own); UI.pcuRaf=false = one request each, as before */\n"
 " const B={m:new Map(),c:null,n:1<<30,nid:0};A.pcu=B;const pcuOff=()=>{try{return UI.pcuRaf===false}catch(e){return false}};\n"
 " const pcuFire=function(t){B.nid=0;const L=B.m;B.m=new Map();B.c=L;B.fr=(B.fr||0)+1;try{for(const[id,f]of L){L.delete(id);if(A.gate){A.q.set(id,f);continue}try{f(t)}catch(e){if(typeof reportError==='function')reportError(e);else nst(()=>{throw e},0)}}}finally{B.c=null}};\n"
 " W.requestAnimationFrame=function(f){if(A.gate){const id=--A.qn;A.q.set(id,f);return id}if(typeof f==='function'&&!pcuOff()){const id=++B.n;B.m.set(id,f);if(!B.nid)B.nid=nraf(pcuFire);return id}let id;id=nraf(function(t){if(A.gate){A.q.set(id,f);return}f(t)});return id};\n"
 " W.cancelAnimationFrame=function(id){if(A.q.delete(id))return;if(id>=(1<<30)&&!A.al.has(id)){if(!B.m.delete(id)&&B.c)B.c.delete(id);if(!B.m.size&&B.nid){ncaf(B.nid);B.nid=0}return}")
rep(OLD_RAF, NEW_RAF, 'task PCU: one browser frame request')
# 2. Slow glow drifts while nothing plays (Ilja, 10 Dec 17:34: "Yes, you can slow the refresh rate. CPU is the most important"): every step of a
#    held glow pattern (pr3AnStep) is a full rebuild of the browser's layer list; with the song stopped it was the only one, 30 a second.
#    While stopped (Mixer closed) a pattern now steps about every 1/150 of its cycle, at most every 150 ms and never faster than before:
#    the 23 s sweep on the lit button moves ~0.2 px a step, the same look. UI.pcuAn=false = every 33 ms as before.
rep("function pr3AnStep(now){pr3AnR=0;",
    "/* task PCU 2: the step interval while nothing plays: 1/150 of the shortest held cycle, 33 to 150 ms (UI.pcuAn=false = 33 ms) */\n"
    "function pcuAnGap(){if(UI.pcuAn===false)return 33;try{if(play.on)return 33}catch(e){return 33}let d=Infinity;for(const[a,o]of PR3A){if(o.d===undefined){try{o.d=+a.effect.getTiming().duration||3000}catch(e){o.d=3000}}if(o.d<d)d=o.d}return Math.max(33,Math.min(150,d/150))}\n"
    "function pr3AnStep(now){pr3AnR=0;")
rep("(now-pr3AnT>=33&&pr3DomAt(now))", "(now-pr3AnT>=pcuAnGap()&&pr3DomAt(now))")

# 3. (1.050 report, Mac trace: forced style/layout 300 ms/s; Push focus box pfbKey+pfbRect 80 ms/s, light engine lspPass on Mixer clicks, lfT1Fade):
#    callbacks that mostly MEASURE the page run at the start of the next frame, before any loop has written styles, so their reads find
#    the layout up to date instead of forcing a new one. pcuFirst(f) = requestAnimationFrame at the front. UI.pcuFirst=false = old order.
rep(" W.cancelAnimationFrame=function(id){if(A.q.delete(id))return;if(id>=(1<<30)&&!A.al.has(id)){if(!B.m.delete(id)&&B.c)B.c.delete(id);",
    " B.f=new Map();B.wf=0;/* pcuFirst goes through the page's whole requestAnimationFrame chain (the report's timers and names), and the innermost one puts it in front */W.pcuFirst=function(f){let o=false;try{o=UI.pcuFirst===false}catch(e){}if(o)return W.requestAnimationFrame(f);B.wf=1;try{return W.requestAnimationFrame(f)}finally{B.wf=0}};\n"
    " W.cancelAnimationFrame=function(id){if(A.q.delete(id))return;if(id>=(1<<30)&&!A.al.has(id)){if(B.f.delete(id))return;if(!B.m.delete(id)&&B.c)B.c.delete(id);", "W.pcuFirst=function")
rep("if(typeof f==='function'&&!pcuOff()){const id=++B.n;B.m.set(id,f);", "if(typeof f==='function'&&!pcuOff()){const id=++B.n;if(B.wf){B.wf=0;B.f.set(id,f)}else B.m.set(id,f);")
rep("const pcuFire=function(t){B.nid=0;const L=B.m;B.m=new Map();B.c=L;B.fr=(B.fr||0)+1;try{for(const[id,f]of L){",
    "const pcuFire=function(t){B.nid=0;const F=B.f;if(F&&F.size){B.f=new Map();for(const[id,f]of F){if(A.gate){A.q.set(id,f);continue}try{f(t)}catch(e){if(typeof reportError==='function')reportError(e);else nst(()=>{throw e},0)}}}const L=B.m;B.m=new Map();B.c=L;B.fr=(B.fr||0)+1;try{for(const[id,f]of L){", "const F=B.f;")
def all_(old,new):
    global s
    if old in s: s=s.replace(old,new)
all_("requestAnimationFrame(lfT1Fade)", "(window.pcuFirst||requestAnimationFrame)(lfT1Fade)")
all_("tA=requestAnimationFrame(lspPass)", "tA=(window.pcuFirst||requestAnimationFrame)(lspPass)")
all_("PFB.raf=requestAnimationFrame(pfbTick)", "PFB.raf=(window.pcuFirst||requestAnimationFrame)(pfbTick)")

# 4. (Ilja 10 Dec 17:34 and 19:34: lower refresh rates where it keeps the look; CPU first) the Map strip's live views (lfMvTick: wave, spectrum,
#    level; 40 ms/s in the 1.050 report) draw at most every 31 ms (about 30 a second) instead of every frame. A forced redraw (zoom, resize,
#    a click on the strip: LFMV.force) still draws at once. UI.pcuMv=false = every frame as before.
A4 = "if(LFMV.t!==t0)API10.n++;return r};try{Object.defineProperty(lfMvTick,'name',{value:'lfMvTick'})}catch(e){}"
rep(A4, A4 + "}\n/* task PCU 4: the Map strip's live views at most about 30 a second (UI.pcuMv=false = every frame) */\n{const _p=lfMvTick;let lt=0;lfMvTick=function(now){if(typeof now==='number'&&UI.pcuMv!==false&&!(LFMV.force>0)&&lt&&now>lt&&now-lt<31){requestAnimationFrame(lfMvTick);return}if(typeof now==='number')lt=now;return _p.apply(this,arguments)};try{Object.defineProperty(lfMvTick,'name',{value:'lfMvTick'})}catch(e){}", "task PCU 4: the Map strip")

open(P, 'w', encoding='utf-8').write(s); print('task PCU edit ok')
