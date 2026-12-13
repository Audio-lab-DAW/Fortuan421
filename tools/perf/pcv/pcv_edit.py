#!/usr/bin/env python3
"""Task PCV (Ilja, 13 Dec 2026: the 1.286 report + Mac trace; "snappy, least CPU, highest frame rate"). Edits to index.html; run again
safely (each edit is skipped when done).

1. A click on a clip envelope (select, no move) no longer rebuilds every track header, the whole Mixer and the devices panel.
   In the 1.286 trace each such click froze the page 160-250 ms (pointerup -> changed(true) -> renderHeaders -> renderMixer + fits).
   A drag that moved the envelope still does the full update.
2. renderHeaders() keeps the Mixer as it is when nothing the Mixer shows has changed (track list, names, colours, devices, sends,
   groups, mute/solo/arm, master, the Mixer settings, the window size and zoom). The selected channel's highlight is moved by class.
   Headless 1.301: renderHeaders 350 ms -> see the PR. UI.pcvMx=false = the Mixer is rebuilt every time, as before.
3. A read phase at the very start of each frame batch (before every other frame callback has written styles): the queued box reads
   (pxSoon) and the stereoscope engine (it measures every header and Mixer screen) now run there, so they no longer force a style
   and layout pass of their own. 1.286 trace: sseTick + mxcSse forced style/layout ~31 ms/s, pxSoon readers ~10 ms/s.
   window.pcuPre(f) = requestAnimationFrame in the read phase. UI.pcvPre=false = as before.
"""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
def rep(old, new, done=None, n=1):
    global s
    if new in s or (done and done in s): return
    assert s.count(old) == n, (old[:90], s.count(old)); s = s.replace(old, new)

# 1. envelope click: no struct rebuild when nothing moved
rep("      if(E.tt&&E.tt!==E.t)toast('Envelope moved to '+E.tt.name)}\n    dirty=true;changed(true);return}",
    "      if(E.tt&&E.tt!==E.t)toast('Envelope moved to '+E.tt.name)}\n    dirty=true;if(E.go||UI.pcvEnv===false)changed(true);/* task PCV 1: a click that only selects changes no data */return}")

# 3a. the read phase in the shared frame batch (AO): B.p runs before B.f (pcuFirst) and B.m
rep("const pcuFire=function(t){B.nid=0;if(B.g&&B.g(t)){B.nid=nraf(pcuFire);return}/* task PCU 18 */",
    "const pcuFire=function(t){B.nid=0;if(B.g&&B.g(t)){B.nid=nraf(pcuFire);return}/* task PCU 18 */"
    "if(B.pre)try{B.pre(t)}catch(e){}/* task PCV 3: read phase */const RP=B.p;if(RP&&RP.size){B.p=new Map();for(const[id,f]of RP){if(A.gate){A.q.set(id,f);continue}try{f(t)}catch(e){if(typeof reportError==='function')reportError(e);else nst(()=>{throw e},0)}}}")
rep("if(typeof f==='function'&&!pcuOff()){const id=++B.n;if(B.wf){B.wf=0;B.f.set(id,f)}else B.m.set(id,f);",
    "if(typeof f==='function'&&!pcuOff()){const id=++B.n;if(B.wp){B.wp=0;B.p.set(id,f)}else if(B.wf){B.wf=0;B.f.set(id,f)}else B.m.set(id,f);")
rep(" W.cancelAnimationFrame=function(id){if(A.q.delete(id))return;if(id>=(1<<30)&&!A.al.has(id)){if(B.f.delete(id))return;",
    " B.p=new Map();B.wp=0;/* task PCV 3: pcuPre = in the read phase, before pcuFirst */W.pcuPre=function(f){let o=false;try{o=UI.pcvPre===false||UI.pcuFirst===false}catch(e){}if(o)return W.requestAnimationFrame(f);B.wp=1;try{return W.requestAnimationFrame(f)}finally{B.wp=0}};\n"
    " W.cancelAnimationFrame=function(id){if(A.q.delete(id))return;if(id>=(1<<30)&&!A.al.has(id)){if(B.p.delete(id))return;if(B.f.delete(id))return;", "W.pcuPre=function")
# 3b. the queued box reads (pxSoon) run in the read phase
rep("window.pxSoon=pxSoon;",
    "window.pxSoon=pxSoon;\n/* task PCV 3: the queued reads run at the very start of the frame batch, before any frame callback writes (pxReadPhase inside the frame\n   function then finds the queue empty). UI.pcvPre=false = in the frame function, as before. */\n"
    "try{AO.pcu.pre=function(now){if(UI.pcvPre===false||document.hidden)return;if(PXQ.m.size||PXR.q.size)pxReadPhase(now)}}catch(e){console.error('task PCV 3',e)}")
# 3c. the stereoscope engine measures and draws in the read phase
rep("SSE.raf=requestAnimationFrame(sseFrame)", "SSE.raf=(window.pcuPre||requestAnimationFrame)(sseFrame)", n=2)

# 2. the Mixer is not rebuilt when nothing it shows changed
MX = r"""/* ===== task PCV 2 (13 Dec, Ilja's 1.286 trace): renderHeaders rebuilt the whole Mixer (and ran its ~12 fit passes) on every header
   update, ~200 ms on the Mac with the Mixer open, for clicks that change nothing in it. Now the Mixer is kept when its signature is the
   same: the tracks without clips, lanes and the live volume/pan (the faders are repainted instead), the master, master devices, the
   page settings (UI), zoom and the window size. The selected channel's highlight moves by class. UI.pcvMx=false = always rebuilt. ===== */
const PCV={mxSkip:0,mxRun:0,sigMs:0};
function pcvMxSig(){const t0=performance.now();let s;try{s=JSON.stringify(S.tracks,(k,v)=>k==='clips'||k==='lanes'||k==='vol'||k==='pan'?undefined:v)+'|'+S.master+'|'+JSON.stringify(S.mfx||null)+'|'+JSON.stringify(UI)+'|'+(ZOOM||1)+'|'+innerWidth+'x'+innerHeight+'|'+(typeof IBCTX!=='undefined'&&IBCTX?1:0)}catch(e){s=null}PCV.sigMs+=performance.now()-t0;return s}
{const _r=renderMixer;renderMixer=function(){const w=document.getElementById('mixWin');if(!w||w.hidden||UI.pcvMx===false)return _r.apply(this,arguments);
  const sig=pcvMxSig(),ms=w.querySelector('.mxs');
  if(sig&&sig===w._pcvSig&&ms&&ms===w._pcvMs&&ms.isConnected&&ms.querySelectorAll(':scope>.mx[data-id]').length===S.tracks.length+1){PCV.mxSkip++;
    for(const mx of ms.querySelectorAll(':scope>.mx[data-id]')){const id=mx.dataset.id,on=id==='master'?selT==='__m':id===selT;if(mx.classList.contains('sel')!==on)mx.classList.toggle('sel',on)}
    try{paintAll(w)}catch(e){}return}
  PCV.mxRun++;const r=_r.apply(this,arguments);w._pcvSig=sig;w._pcvMs=w.querySelector('.mxs');return r};
 try{Object.defineProperty(renderMixer,'name',{value:'renderMixer'})}catch(e){}}
window.PCV_HOOKS={stat:()=>Object.assign({},PCV)};
/* ===== end of task PCV 2 ===== */
"""
rep("function mxkHdrOnly(fn){MXK.hoOn++;try{return fn()}finally{MXK.hoOn--}}\n",
    "function mxkHdrOnly(fn){MXK.hoOn++;try{return fn()}finally{MXK.hoOn--}}\n" + MX, "task PCV 2 (13 Dec")
open(P, 'w', encoding='utf-8').write(s); print('pcv edits ok')
