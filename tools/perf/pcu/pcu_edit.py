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


# 5. (1.050 report: page heap 588 MB after hours; the app here stays near 30 MB, so something grows only on the Mac) the report lists the
#    biggest holders: every top-level name of the page, its size estimated by walking what it reaches (each object counted once, the
#    biggest root first claims what roots share), at most about 1.5 s. UI.pcuMem=false = left out.
A5 = "function pr2Download(fn,txt){"
rep(A5, "/* task PCU 5: who holds the page's memory (estimated sizes of the top-level names) */\n"
 "function pcuMemLines(){if(UI.pcuMem===false)return[];const t0=performance.now(),names=new Set();"
 "for(const sc of document.scripts){if(sc.src)continue;const re=/^(?:const|let|var)\\s+([A-Za-z_$][\\w$]*)\\s*=/gm;let m;const tx=sc.textContent;while((m=re.exec(tx)))names.add(m[1])}"
 "for(const k of Object.keys(window))names.add(k);const seen=new WeakSet(),R=[];let left=4e6,cut=false;"
 "const walk=root=>{let b=0,n=0;const st=[root];while(st.length){const o=st.pop();if(o==null)continue;const ty=typeof o;"
 "if(ty==='string'){b+=12+o.length;continue}if(ty!=='object'&&ty!=='function')continue;if(seen.has(o))continue;seen.add(o);n++;"
 "if(--left<0||(n&4095)===0&&performance.now()-t0>1500){cut=true;break}"
 "if(ArrayBuffer.isView(o)){b+=o.byteLength+64;continue}if(o instanceof ArrayBuffer){b+=o.byteLength+32;continue}"
 "if(o instanceof Node||o instanceof Window||o instanceof BaseAudioContext||o instanceof AudioNode||ty==='function'){b+=64;continue}"
 "if(o instanceof Map){b+=48+40*o.size;for(const[k,v]of o){st.push(k,v)}continue}if(o instanceof Set){b+=48+24*o.size;for(const v of o)st.push(v);continue}"
 "if(Array.isArray(o)){b+=16+8*o.length;for(let i=0;i<o.length;i++)st.push(o[i]);continue}"
 "let ks;try{ks=Object.keys(o)}catch(e){continue}b+=24+12*ks.length;for(const k of ks){let v;try{v=o[k]}catch(e){continue}if(v!=null&&typeof v!=='number'&&typeof v!=='boolean')st.push(v)}}"
 "return[b,n]};"
 "for(const nm of names){if(cut)break;let v;try{v=(0,eval)(nm)}catch(e){continue}if(v==null||typeof v!=='object'&&typeof v!=='string')continue;const[b,n]=walk(v);if(b>2e6)R.push([nm,b,n])}"
 "R.sort((a,b)=>b[1]-a[1]);let mem='';try{mem=' · heap now '+(performance.memory.usedJSHeapSize/1048576).toFixed(0)+' MB'}catch(e){}"
 "return['','== MEMORY HOLDERS (estimated; top-level names, what each reaches first'+mem+', '+(performance.now()-t0).toFixed(0)+' ms'+(cut?', cut short':'')+')']"
 ".concat(R.length?R.slice(0,20).map(r=>'  '+(r[1]/1048576).toFixed(1).padStart(7)+' MB  '+r[0]+'  ('+r[2]+' objects)'):['  none over 2 MB'])}\n"
 "{const _ps=pr2Sections;pr2Sections=function(){const L=_ps.apply(this,arguments);try{L.push(...pcuMemLines())}catch(e){L.push('','== MEMORY HOLDERS failed: '+e)}return L}}\n"
 + A5, "function pcuMemLines(")


# 6. (zoom and scroll snags: forced style passes in the frame, headless zoom trace: pan stereoscopes pnsLay 96 ms in 3 s, the light engine
#    re-measuring the headers when a pinch ends 82 ms, the devices scrollbar place 40 ms) these measuring callbacks run at the front of the
#    next frame (pcuFirst), before the loops write styles; the light engine's re-measure after a pinch moves there too (one frame later).
all_("let q=0;const soon=()=>{if(q)return;q=requestAnimationFrame(()=>{q=0;pnsLay()})};", "let q=0;const soon=()=>{if(q)return;q=(window.pcuFirst||requestAnimationFrame)(()=>{q=0;pnsLay()})};")
all_("const soon=()=>{if(!q)q=requestAnimationFrame(place)};", "const soon=()=>{if(!q)q=(window.pcuFirst||requestAnimationFrame)(place)};")
all_("if(room){room.flatDirty=true;room.hot=false;try{lspRoom(room)}catch(e){console.error('light engine (LSP)',e)}}}return}",
     "if(room){room.flatDirty=true;room.hot=false;const go=()=>{try{lspRoom(room)}catch(e){console.error('light engine (LSP)',e)}};if(window.pcuFirst&&UI.pcuFirst!==false)window.pcuFirst(go);else go()}}return}")


# 7. ascAddY (the add-track row's height for the arrangement drawing) measured the headers inside drawArr on every zoom frame (a forced
#    style pass, 44 ms in 3 s): when its key changes it now keeps the last value for this frame and measures at the front of the next one.
A7 = "if(k!==ASCY.k||n-ASCY.t>2000){ASCY.k=k;ASCY.t=n;const ab=hdrin.querySelector('.addrow button'),ar=ab&&ab.closest('.addrow');ASCY.v=ab&&ar?ar.offsetTop+ab.offsetTop+ab.offsetHeight/2:TOTH+34}return ASCY.v}"
rep(A7, "if(k!==ASCY.k||n-ASCY.t>2000){ASCY.k=k;ASCY.t=n;const ms=()=>{const ab=hdrin.querySelector('.addrow button'),ar=ab&&ab.closest('.addrow');ASCY.v=ab&&ar?ar.offsetTop+ab.offsetTop+ab.offsetHeight/2:TOTH+34};"
 "/* task PCU 7: measured at the front of the next frame (one frame late while zooming) instead of forcing a style pass in drawArr */"
 "if(ASCY.v!=null&&window.pcuFirst&&UI.pcuFirst!==false){if(!ASCY.q){ASCY.q=1;window.pcuFirst(()=>{ASCY.q=0;ms();try{dirty=true}catch(e){}})}}else ms()}return ASCY.v}", "task PCU 7")


# 9. (Ilja's 1.050 reports 10 Dec 23:18/23:19, Mac traces: every page freeze over 400 ms (0.5 to 1.3 s, after Stop, on clicks) is one main-thread
#    task posted by audioWorklet.addModule of an OfflineAudioContext. Chrome runs ALL offline contexts' worklets on one shared thread; making a
#    new offline context's worklet waits (blocking the page) until that thread finishes the render it is doing (the loudness Map renders the song
#    piece by piece, about 1 s each). Now addModule on an offline context waits, without blocking, until no offline render is running.
#    UI.pcuOff=false = as before. Also inserted before the page's own startRendering wrappers so it counts only the real render.
A9 = "let UNDO=[],REDO=[],saveT=null;"
rep(A9, "/* task PCU 9: an offline context's addModule waits (async) while another offline render runs on Chrome's shared offline worklet thread */\n"
 "{const OP=window.OfflineAudioContext&&OfflineAudioContext.prototype,AW=window.AudioWorklet&&AudioWorklet.prototype,D=window.BaseAudioContext&&Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'audioWorklet');"
 "if(OP&&AW&&D&&D.get&&OP.startRendering&&AW.addModule){const Q=window.PCUOFF={on:new Set(),wait:[],ofw:new WeakSet(),held:0,ms:0,renders:0};"
 "const busy=()=>{for(const c of Q.on){if(c.state==='running')return true}return false};"
 "const flush=()=>{if(busy()||!Q.wait.length)return;const L=Q.wait;Q.wait=[];for(const f of L)f()};Q.flush=flush;"
 "const g=D.get;Object.defineProperty(BaseAudioContext.prototype,'audioWorklet',{configurable:true,enumerable:D.enumerable,get(){const w=g.call(this);try{if(w&&this instanceof OfflineAudioContext)Q.ofw.add(w)}catch(e){}return w}});"
 "const sr=OP.startRendering;OP.startRendering=function(){const c=this;Q.renders++;Q.on.add(c);const fin=()=>{Q.on.delete(c);try{c.removeEventListener('statechange',flush)}catch(e){}flush()};try{c.addEventListener('statechange',flush)}catch(e){}"
 "let p;try{p=sr.apply(this,arguments)}catch(e){fin();throw e}Promise.resolve(p).then(fin,fin);return p};"
 "const am=AW.addModule;AW.addModule=function(){const me=this,a=arguments;let off=false;try{off=typeof UI==='object'&&UI&&UI.pcuOff===false}catch(e){}"
 "if(off||!Q.ofw.has(me)||!busy())return am.apply(me,a);Q.held++;const t0=performance.now();"
 "return new Promise((res,rej)=>{let ok=false;const go=()=>{if(ok)return;ok=true;Q.ms+=performance.now()-t0;try{res(am.apply(me,a))}catch(e){rej(e)}};Q.wait.push(go);setTimeout(go,8000)})}}}\n" + A9, "task PCU 9:")



rep("/* task PCU 9: an offline context", "/* task PCU 10: when the arrangement is being zoomed or scrolled (registered early so no other wheel handler can hide it) */const PCUG={t:-1e9,skip:0};addEventListener('wheel',e=>{const t=e.target;if(t&&t.closest&&!t.closest('.fwin,#fx,#set,#ib,.sheet,#kbov,#pr,select,input,textarea'))PCUG.t=performance.now()},{capture:true,passive:true});\n"
 "/* task PCU 9: an offline context", "const PCUG={")
# 10. (1.091 report 11 Dec 03:43, Ilja: zooming is extremely slow, unusable; trace: page main thread 94 % busy with the Mixer open, a third in
#     forced style passes from ~30 ambient features) while the arrangement is being zoomed or scrolled (a wheel or pinch over it in the last
#     300 ms), the ambient views wait: pan scopes and stereoscopes, the T+ fade and the light engine skip; Mixer, meters, device pictures and
#     the Map views draw at most about 8 a second. They catch up when the gesture ends. UI.pcuGest=false = as before.
A10 = "function pr2Download(fn,txt){"
rep(A10, "/* task PCU 10: ambient views wait while the arrangement is being zoomed or scrolled */\n"
 "function pcuGest(){try{if(UI.pcuGest===false)return false}catch(e){return false}return performance.now()-PCUG.t<300}window.pcuGest=pcuGest;\n"
 ""
 "function pcuThr(f,ms){let lt=0;return function(){if(pcuGest()){const n=performance.now();if(n-lt<ms){PCUG.skip++;return}lt=n}else lt=0;return f.apply(this,arguments)}}\n"
 "function pcuSkip(f){return function(){if(pcuGest()){PCUG.skip++;return}return f.apply(this,arguments)}}\n"
 "drawMixer=pcuThr(drawMixer,120);trackMeters=pcuThr(trackMeters,120);drawViz=pcuThr(drawViz,120);ufScTick=pcuSkip(ufScTick);w9PanDraw=pcuSkip(w9PanDraw);lfT1Fade=pcuSkip(lfT1Fade);\n"
 + A10, "task PCU 10: ambient views wait")
rep("function lspPass(){tA=0;if(!fadT)lspFadTick();",
    "function lspPass(){if(window.pcuGest&&pcuGest()){tA=(window.pcuFirst||requestAnimationFrame)(lspPass);return}/* task PCU 10 */tA=0;if(!fadT)lspFadTick();", "/* task PCU 10 */tA=0;")
rep("&&lt&&now>lt&&now-lt<31){requestAnimationFrame(lfMvTick);return}",
    "&&lt&&now>lt&&now-lt<(window.pcuGest&&pcuGest()?120:31)){requestAnimationFrame(lfMvTick);return}", "pcuGest()?120:31")


# 11. (Ilja 11 Dec 04:22, "all of them": lever 4) device pictures and the Mixer draw at most about 30 a second (every frame before; the Map views
#     already were); lever 6: Light mode at Lightest (body.fxmin, the existing no-effects look) also stops the light engine and hides its lights.
#     UI.pcuCap=false = every frame as before.
A11 = "drawMixer=pcuThr(drawMixer,120);"
rep(A11, "/* task PCU 11: ambient pictures at most ~30 a second */function pcuCap(f,ms){let lt=0;return function(){let off=false;try{off=UI.pcuCap===false}catch(e){}const n=performance.now();if(!off&&lt&&n>lt&&n-lt<ms)return;lt=n;return f.apply(this,arguments)}}\n"
 "drawMixer=pcuCap(drawMixer,31);drawViz=pcuCap(drawViz,31);\n" + A11, "task PCU 11: ambient pictures")
rep("function lspPass(){if(window.pcuGest&&pcuGest())",
    "function lspPass(){if(document.body.classList.contains('fxmin')){tA=0;return}/* task PCU 11: no lights in Lightest */if(window.pcuGest&&pcuGest())", "task PCU 11: no lights in Lightest")
rep(A11, "(function(){const st=document.createElement('style');st.id='pcuMinCss';st.textContent='body.fxmin i[class^=lsp]{display:none!important}';document.head.appendChild(st)})();\n"+A11, "pcuMinCss")


# 12. (lever 1, first feature; 1.091 trace: ufScTick's box reads were the biggest forced-layout source, 26 ms/s of style + 23 % of all
#     getBoundingClientRect time) the header pan scopes learn which headers are on screen from an IntersectionObserver and their sizes from a
#     ResizeObserver (read in its callback, after the browser's own layout), so a scope tick reads no boxes. UI.pcuSc=false = as before.
rep("const hr=H.getBoundingClientRect();let any=false;UFS.n=0;", "let any=false;UFS.n=0;const PV=pcuScVis(H);let hr=null;", "const PV=pcuScVis(H)")
rep("for(const p of H.querySelectorAll('.zw>.lfpw')){const r=p.getBoundingClientRect();if(!r.width||r.bottom<hr.top||r.top>hr.bottom)continue;",
    "for(const p of H.querySelectorAll('.zw>.lfpw')){if(PV){pcuScWatch(p);if(!PV.has(p))continue}else{if(!hr)hr=H.getBoundingClientRect();const r=p.getBoundingClientRect();if(!r.width||r.bottom<hr.top||r.top>hr.bottom)continue}", "pcuScWatch(p)")
rep("if(p.matches('.hdr .zw>.lfpw:not(.lfpf)')){const pw=p.clientWidth,ph=p.clientHeight;",
    "if(p.matches('.hdr .zw>.lfpw:not(.lfpf)')){const pw=p._pcw!=null&&UI.pcuSc!==false?p._pcw:p.clientWidth,ph=p._pch!=null&&UI.pcuSc!==false?p._pch:p.clientHeight;", "p._pcw!=null&&UI.pcuSc")
A12 = "function ufScTick(){"
rep(A12, "/* task PCU 12: which header pans are on screen, and their sizes, without reading boxes in the tick */\n"
 "const PCUSC={io:null,ro:null,H:null,vis:new Set(),seen:new WeakSet()};\n"
 "function pcuScVis(H){if(UI.pcuSc===false||typeof IntersectionObserver!=='function'||typeof ResizeObserver!=='function')return null;\n"
 " if(PCUSC.H!==H){try{PCUSC.io&&PCUSC.io.disconnect();PCUSC.ro&&PCUSC.ro.disconnect()}catch(e){}PCUSC.H=H;PCUSC.vis=new Set();PCUSC.seen=new WeakSet();\n"
 "  PCUSC.io=new IntersectionObserver(es=>{for(const e of es){if(e.isIntersecting&&e.boundingClientRect.width>0)PCUSC.vis.add(e.target);else PCUSC.vis.delete(e.target)}},{root:H});\n"
 "  PCUSC.ro=new ResizeObserver(es=>{for(const e of es){const t=e.target;t._pcw=t.clientWidth;t._pch=t.clientHeight}})}\n"
 " for(const p of PCUSC.vis)if(!p.isConnected)PCUSC.vis.delete(p);return PCUSC.vis}\n"
 "function pcuScWatch(p){if(PCUSC.seen.has(p))return;PCUSC.seen.add(p);try{PCUSC.io.observe(p);PCUSC.ro.observe(p)}catch(e){}}\n" + A12, "const PCUSC=")


# 13. (lever 1, more features; 1.091 trace) (a) the pan stereoscopes' layout pass (pnsLay, 28 ms/s of forced style, ~14 runs a second) ran on
#     every class change of a header; class-only changes now run it at most every 150 ms (new or removed headers and size changes still at
#     once). (b) the Mixer pans re-measured their geometry 24 times a second (w9PanGeo, 24 ms/s): their ResizeObserver marked them changed on
#     every report; now only when the box really changed by half a pixel or more. UI.pcuL1=false = as before.
rep("new MutationObserver(ms=>{for(const m of ms){const t=m.target;if(t===H||(t.classList&&(t.classList.contains('zw')||t.classList.contains('hdr')))){soon();return}if(m.type==='attributes'&&t===H){soon();return}}})",
    "new MutationObserver(ms=>{const lazy=UI.pcuL1!==false;let cls=false;for(const m of ms){const t=m.target;if(m.type==='childList'&&(t===H||(t.classList&&(t.classList.contains('zw')||t.classList.contains('hdr'))))){soon();return}if(t===H||(t.classList&&(t.classList.contains('zw')||t.classList.contains('hdr')))){if(!lazy){soon();return}cls=true}}"
    "/* task PCU 13: class-only changes at most every 150 ms */if(cls&&!PCUPN.t)PCUPN.t=setTimeout(()=>{PCUPN.t=0;soon()},150)})", "task PCU 13: class-only")
rep("if(!PM3C.ro)PM3C.ro=new ResizeObserver(es=>{for(const e of es)e.target._pm3cD=1});",
    "if(!PM3C.ro)PM3C.ro=new ResizeObserver(es=>{for(const e of es){const t=e.target,r=e.contentRect;if(UI.pcuL1===false||t._pm3cW==null||Math.abs(r.width-t._pm3cW)>=.5||Math.abs(r.height-t._pm3cH)>=.5){t._pm3cW=r.width;t._pm3cH=r.height;t._pm3cD=1}}});/* task PCU 13: only a real size change */", "task PCU 13: only a real size change")
rep("function ufScTick(){", "const PCUPN={t:0};/* task PCU 13 */\nfunction ufScTick(){", "const PCUPN=")

# 14. (lever 1, glass; 1.091 trace gleSync 23 ms/s + gbLayout) the docked-glass layout check (gbLayout, with gleSync twice inside) read boxes
#     4 times a second while drawing and every 700 ms. Now it runs only when something it depends on changed (window size, zoom, the body's
#     classes, track count, a size change of the glass panels or the arrangement), or at least every 1.5 s. Explicit refreshes run at once.
#     UI.pcuGl=false = as before.
A14 = "ends on what was cut away */try{if(GLE.on)gleSync()}catch(e){}return r}}\n"
rep(A14, A14 + "/* task PCU 14: the glass layout check runs only when something it depends on changed */\n"
 "const PCUGL={s:'',t:0,r:false,n:0,f:0,ro:null,seen:new WeakSet(),skip:0};\n"
 "function pcuGlSig(){if(!PCUGL.ro&&typeof ResizeObserver==='function')PCUGL.ro=new ResizeObserver(()=>{PCUGL.n++});\n"
 " if(PCUGL.ro)for(const e of[arr,GLE.cv,...GLIDS.map(i=>document.getElementById(i)),document.getElementById('fx')])if(e&&!PCUGL.seen.has(e)){PCUGL.seen.add(e);try{PCUGL.ro.observe(e)}catch(x){}}\n"
 " return [innerWidth,innerHeight,ZOOM,document.body.className,UI.tracksRight?1:0,S.tracks.length,GLE.on?1:0,GLE.lv,PCUGL.n].join('|')}\n"
 "{const _l=gbLayout;gbLayout=function(){if(UI.pcuGl!==false&&!PCUGL.f){const n=performance.now(),s=pcuGlSig();if(s===PCUGL.s&&n-PCUGL.t<1500){PCUGL.skip++;return PCUGL.r}PCUGL.s=s;PCUGL.t=n}\n"
 "  const r=_l.apply(this,arguments);PCUGL.r=r;return r}}\n"
 "{const _c=gbCopy;gbCopy=function(fast){if(fast)return _c.apply(this,arguments);PCUGL.f=1;try{return _c.apply(this,arguments)}finally{PCUGL.f=0;if(UI.pcuGl!==false){PCUGL.s=pcuGlSig();PCUGL.t=performance.now()}}}}\n", "const PCUGL=")

# 15. (1.106 trace: every zoom that rebuilt the track headers froze the page 150-250 ms) the pan scopes' layout pass added its two marks to
#     each new header and then measured it, one header at a time (17 style passes of 3-9 ms), and each new header meter's peak mark read
#     its height at once (another 10-17 passes). Now all marks are added first and measured in one pass, and a new peak mark waits one
#     frame for its height from the ResizeObserver. UI.pcuL1=false = as before.
rep("if(RD)for(const w of WS){if(!seen.has(w))continue;const o={ow:w.offsetWidth};",
    "if(RD&&UI.pcuL1!==false)for(const w of WS)if(!seen.has(w)){seen.add(w);w.insertAdjacentHTML('beforeend','<i class=\"pnsC\"></i><i class=\"pnsP\"></i>');const n=w.querySelector('.hpd .hpn');if(n)new MutationObserver(()=>pnsN(w)).observe(n,{attributes:true,attributeFilter:['x2']})}/* task PCU 15: all new headers first, then one measuring pass */\n  if(RD)for(const w of WS){if(!seen.has(w))continue;const o={ow:w.offsetWidth};", "task PCU 15: all new headers first")
rep("let H=0;try{H=INM.hpx(u.parentElement)}catch(e){}if(!(H>0))H=u.parentElement.clientHeight||0;",
    "let H=0;try{H=INM.hpx(u.parentElement)}catch(e){}if(!(H>0)){if(UI.pcuL1!==false)return;/* task PCU 15: the height comes from the ResizeObserver next frame */H=u.parentElement.clientHeight||0}", "task PCU 15: the height comes")

# 17. (1.110 trace: zooming = 10-20 fps, the graphics side re-rasterized ~900 tiles a second more) while a zoom holds the track headers
#     (#hdrin.uvz), the header lights follow every row with a new clip each frame, and each clip change re-rasterizes the light pools. The
#     lights are now hidden while the zoom holds and come back when it rests (headless: 1456 -> 447 raster tasks for the same pinch). The
#     glide after a grab or a swipe (UV_HOOKS.flinging) now counts as a gesture too, like the wheel: the ambient drawing pauses or slows.
#     UI.pcuUvL=false = lights stay during a zoom; UI.pcuGest=false also turns the glide part off.
rep("function pcuGest(){try{if(UI.pcuGest===false)return false}catch(e){return false}return performance.now()-PCUG.t<300}",
    "function pcuGest(){try{if(UI.pcuGest===false)return false}catch(e){return false}if(performance.now()-PCUG.t<300)return true;/* task PCU 17: the glide too */try{return!!(typeof UV_HOOKS!=='undefined'&&UV_HOOKS.flinging&&UV_HOOKS.flinging())}catch(e){return false}}\n"
    "/* task PCU 17: no header lights while a zoom holds the headers */\n"
    "setTimeout(()=>{try{if(UI.pcuUvL===false)return;const s=document.createElement('style');s.id='pcuUvL';s.textContent='#hdrin.uvz .lspL{opacity:0!important}';document.head.appendChild(s)}catch(e){}},0);", "task PCU 17: the glide too")

# 18. (1.110 trace, stopped: 169 page frames a second on the 240 Hz screen while the automatic frame cap draws 60) the cap only gated the
#     main drawing loop (frame0); every other animation-frame loop (pfbTick, s1Loop, lfTk, smTick, lspPass, pr3 loops ...) still ran on
#     every refresh, and each refresh cost a full style/layer/paint pass (~2 ms, 350 ms a second). Now the one batched browser frame
#     (task PCU) is skipped as a whole on the refreshes the cap leaves out: nothing runs, the list waits for the next drawing refresh.
#     The cap's own bookkeeping and fpsTrack still see every refresh. Only with Screen updates = Automatic. UI.pcuDg=false = as before.
rep("const pcuFire=function(t){B.nid=0;", "const pcuFire=function(t){B.nid=0;if(B.g&&B.g(t)){B.nid=nraf(pcuFire);return}/* task PCU 18 */", "if(B.g&&B.g(t))")
A18 = "try{if(!UI.pr3DynInit){UI.pr3DynInit=1;"
rep(A18, "/* task PCU 18: the refreshes the automatic cap leaves out run nothing at all */\n"
 "try{AO.pcu.g=t=>{try{if(UI.pcuDg===false||!pr3DynOn())return false}catch(e){return false}if(pr3DynGate(t))return false;try{fpsTrack(t)}catch(e){}return true}}catch(e){}\n" + A18, "AO.pcu.g=t=>")

# 19. (1.111 trace, playing, Mixer open: style recalculation 400 ms a second) three body:has(#ib:not([hidden])) / body:has(#set:not([hidden]))
#     rules (the browser and Settings z-index tweaks) made every element added or removed anywhere (light pools, header rebuilds) invalidate
#     <body> and restyle the page's spans, ~300 times a second. Same fix as task PX 2a: classes on <body> set from the two windows' hidden flag.
rep("`body:has(#ib:not([hidden])) #kbov#kbov{z-index:9010!important}body:has(#set:not([hidden])) #kbov#kbov{z-index:60!important}`+`body:has(#ib:not([hidden])) #ibTry#ibTry{z-index:9005!important}body:has(#set:not([hidden])) #ibTry#ibTry{z-index:8999!important}`",
    "`body.pcuib #kbov#kbov{z-index:9010!important}body.pcuset #kbov#kbov{z-index:60!important}`+`body.pcuib #ibTry#ibTry{z-index:9005!important}body.pcuset #ibTry#ibTry{z-index:8999!important}`/* task PCU 19: was body:has() */", "/* task PCU 19: was body:has() */`")
rep("html body:has(#set:not([hidden])) #hczEd#hczEd{z-index:8990!important}", "html body.pcuset #hczEd#hczEd{z-index:8990!important}", "html body.pcuset #hczEd")
A19 = "/* ===== (task PX 2a) the export pill's"
rep(A19, "/* ===== task PCU 19: body.pcuib / body.pcuset follow the instrument browser and Settings windows (were body:has() rules) ===== */\n"
 "function pcuHasSync(){const b=document.body;for(const [id,c] of [['ib','pcuib'],['set','pcuset']]){const e=document.getElementById(id),on=!!e&&!e.hidden;if(b.classList.contains(c)!==on)b.classList.toggle(c,on)}}\n"
 "try{const mo=new MutationObserver(pcuHasSync),hook=()=>{for(const id of ['ib','set']){const e=document.getElementById(id);if(e&&!e._pcuHo){e._pcuHo=1;mo.observe(e,{attributes:true,attributeFilter:['hidden']})}}pcuHasSync()};hook();setTimeout(hook,0);setTimeout(hook,3000)}catch(e){console.error('task PCU 19',e)}\n" + A19, "function pcuHasSync(")

# 20. (Ilja, 11 Dec 14:24: "the levels sometimes flash white when you zoom") PCU 15 lets a new header meter's peak mark wait for its height
#     from the ResizeObserver, but the mark was already stretched to full height and kept the stylesheet's white background for that frame:
#     a white bar over the level. Now it stays clear until its height is known, and the next frame draws it.
rep("if(!(H>0)){if(UI.pcuL1!==false)return;/* task PCU 15: the height comes from the ResizeObserver next frame */",
    "if(!(H>0)){if(UI.pcuL1!==false){u.style.background='transparent';u._b=null;return}/* task PCU 15: the height comes from the ResizeObserver next frame; task PCU 20: clear until then (was a white flash) */",
    "task PCU 20: clear until then")

# 21. (Ilja, 11 Dec 14:24, build 174: zooming is smooth now; "the levels snag a lot", the Mixer's scrolling waves and levels skip frames)
#     drawMixer already draws on every second drawing frame (FRN%2, ~30 a second, one history row each); PCU 11's 31 ms cap on top dropped
#     calls that came 1-2 ms early, so the scrolling waves moved unevenly (~15-30 rows a second), and while the arrangement was zoomed or
#     scrolled the meters and the Mixer dropped to ~8 a second (PCU 10). Now the cap only guards fast screens (15 ms) and during a gesture
#     the meters and the Mixer keep every second frame (24 ms).
rep("drawMixer=pcuThr(drawMixer,120);trackMeters=pcuThr(trackMeters,120);", "drawMixer=pcuThr(drawMixer,24);trackMeters=pcuThr(trackMeters,24);/* task PCU 21: was 120 */", "/* task PCU 21: was 120 */")
rep("drawMixer=pcuCap(drawMixer,31);", "drawMixer=pcuCap(drawMixer,15);/* task PCU 21: was 31 */", "/* task PCU 21: was 31 */")

# 22. (Ilja, 11 Dec 15:27, build 176: "the scrolling waves are still quite laggy") the Mixer's scrolling waves move one row (~1.5 px) on
#     every second drawing frame, so they step 30 times a second. Now the frames in between redraw only the wave views (no meters, no history,
#     no read-outs), slid down by the part of a row that time says has passed since the last row: the wave glides at the drawing rate. The
#     history keeps its pace (one row per second frame). Cost: the wave views draw twice as often. UI.pcuWt=false = as before.
rep("function drawMixer(){const w=$('#mixWin');if(!w||w.hidden||!MXV)return;if(FRN%2)return;",
    "function drawMixer(){const w=$('#mixWin');if(!w||w.hidden||!MXV)return;const pcuT=FRN%2?(UI.pcuWt!==false&&(play.on||LIVE.size>0)):false;if(FRN%2&&!pcuT)return;/* task PCU 22: in-between frames redraw the scrolling waves only */",
    "/* task PCU 22: in-between frames")
rep("const slow=!(drawMixer.k=((drawMixer.k|0)+1)%8);", "const slow=!pcuT&&!(drawMixer.k=((drawMixer.k|0)+1)%8);", "const slow=!pcuT&&")
rep("const live=ctx&&aL;if(!cv.dataset.v){", "if(pcuT&&view!=='wave')continue;const live=ctx&&aL;if(!cv.dataset.v){", "if(pcuT&&view!=='wave')continue;")
rep("if(off){H0.i=(H0.i+1)%200;", "if(off){if(pcuT)continue;H0.i=(H0.i+1)%200;", "if(off){if(pcuT)continue;")
rep("if(view!=='meter'){const fm=cv._fm", "if(view!=='meter'&&!pcuT){const fm=cv._fm", "if(view!=='meter'&&!pcuT){")
rep("}H0.i=(H0.i+1)%200;H0.l[H0.i]=pl;H0.r[H0.i]=pr;\n    const cm=mxCol(view),pkv=Math.max(pl,pr);H0.avg=",
    "}let pcuO=0;if(pcuT){const dt=performance.now()-(H0.pt||0);pcuO=Math.min(1,dt/(H0.pd||33))*H/Math.min(200,Math.floor(H/1.5))}else{const n3=performance.now();if(H0.pt){const d3=n3-H0.pt;if(d3<80)H0.pd=(H0.pd||d3)*.8+d3*.2}H0.pt=n3;H0.i=(H0.i+1)%200;H0.l[H0.i]=pl;H0.r[H0.i]=pr}\n    const cm=mxCol(view),pkv=Math.max(pl,pr);if(!pcuT){H0.avg=",
    "let pcuO=0;if(pcuT)")
rep("if(live&&pkv>.04&&pkv>H0.avg*1.55+.01&&H0.hg>=3){H0.h[H0.i]=1;H0.hg=0}\n    if(cm==='tri'||cm==='bass'||view==='fun'){mxBands(",
    "if(live&&pkv>.04&&pkv>H0.avg*1.55+.01&&H0.hg>=3){H0.h[H0.i]=1;H0.hg=0}}\n    if(!pcuT&&(cm==='tri'||cm==='bass'||view==='fun')){mxBands(",
    "if(!pcuT&&(cm==='tri'")
rep("y=k*H/rows,rh=", "y=k*H/rows+pcuO,rh=", "y=k*H/rows+pcuO,rh=")
rep("y=k*H/rows+H/rows/2;if(px)", "y=k*H/rows+H/rows/2+pcuO;if(px)", "H/rows/2+pcuO;if(px)")
rep("const y=k*H/rows,fade=1-k/rows*.8;g.globalAlpha=.2", "const y=k*H/rows+pcuO,fade=1-k/rows*.8;g.globalAlpha=.2", "const y=k*H/rows+pcuO,fade=1-k/rows*.8")
rep("const y=k*H/rows+H/rows/2,fade=1-k/rows*.7", "const y=k*H/rows+H/rows/2+pcuO,fade=1-k/rows*.7", "H/rows/2+pcuO,fade=1-k/rows*.7")

# 22b. a channel that had no full Mixer frame yet (no hit rows, no colour bands) is skipped on the in-between frames (TypeError on H0.h)
rep("let pcuO=0;if(pcuT){const dt=", "let pcuO=0;if(pcuT){if(!H0.pt||!H0.h||((cm0=>cm0==='tri'||cm0==='bass')(mxCol(view))&&!H0.bc))continue;/* task PCU 22b */const dt=", "/* task PCU 22b */")

# 23. (Ilja, 11 Dec 16:09: "don't instantly go into CPU saving mode when you press pause ... let the levels and the visuals run out at normal
#     FPS for a second or two, three, so the reverbs show live; but if you start moving the arrangement it goes to saving at once") the Mixer's
#     every-frame level bars (PR3 13), its gliding waves (PCU 22) and the stereoscopes (SSE) all stopped the moment playback stopped. Now they
#     keep going for 3 s after Stop (pcuTail), unless the arrangement is being moved or zoomed (pcuGest). UI.pcuTail=false = as before.
A23 = "/* task PCU 18: the refreshes the automatic cap leaves out run nothing at all */"
rep(A23, "/* task PCU 23: the run-out after Stop */const PCUTL={p:false,t:-1e9};function pcuTail(){try{if(UI.pcuTail===false||play.on)return false;const n=performance.now();return n-PCUTL.t<3000&&!(window.pcuGest&&pcuGest())}catch(e){return false}}window.pcuTail=pcuTail;\n"
 "{const _f=frame0;frame0=function(now){try{const p=!!play.on;if(PCUTL.p&&!p)PCUTL.t=performance.now();PCUTL.p=p}catch(e){}return _f.apply(this,arguments)};try{Object.defineProperty(frame0,'name',{value:'frame0'})}catch(e){}}\n" + A23, "const PCUTL=")
rep("const pcuT=FRN%2?(UI.pcuWt!==false&&(play.on||LIVE.size>0)):false;", "const pcuT=FRN%2?(UI.pcuWt!==false&&(play.on||LIVE.size>0||(window.pcuTail&&pcuTail()))):false;", "LIVE.size>0||(window.pcuTail&&pcuTail()))):false;")
rep("UI.pr3Fm!==false&&UI.pr3Mk!==false&&(play.on||LIVE.size>0)&&now-(PR3.fbT||0)>=14", "UI.pr3Fm!==false&&UI.pr3Mk!==false&&(play.on||LIVE.size>0||(window.pcuTail&&pcuTail()))&&now-(PR3.fbT||0)>=14", "(window.pcuTail&&pcuTail()))&&now-(PR3.fbT")
rep("function sseTick(){try{if(document.hidden)return;\n  const nb=typeof nbMLive==='function'&&nbMLive(),web=!!(ctx&&ctx.state==='running'),keys=typeof LIVE==='object'&&LIVE&&LIVE.size>0,go=(play.on||keys)&&(web||nb);",
    "function sseTick(){try{if(document.hidden)return;\n  const nb=typeof nbMLive==='function'&&nbMLive(),web=!!(ctx&&ctx.state==='running'),keys=typeof LIVE==='object'&&LIVE&&LIVE.size>0,go=(play.on||keys||(window.pcuTail&&pcuTail()))&&(web||nb);/* task PCU 23: the run-out after Stop */", "go=(play.on||keys||(window.pcuTail")

open(P, 'w', encoding='utf-8').write(s); print('task PCU edit ok')
