#!/usr/bin/env python3
"""Task PX 2e: three box reads move to the frame's read phase (before anything writes).
Before (style_trace.py --settings --why, cloud 4k, playing): three loops read boxes (getBoundingClientRect) right after other code wrote to
the page, so each read forced a style recalc and a layout of its own:
  - ufScTick (task UF3, the pans' scopes in the track headers), a setInterval of 50 ms: 'FORCED style ufScTick' + 'FORCED layout ufScTick';
  - ovReach (lane F's N1: windows keep their grab strip on screen), a setInterval of 1 s: 'FORCED style ovReach', 34 elements;
  - lfCtlFade's upd (the live fix that fades the Controls button as the pointer comes near), its own animation frame per pointer move,
    which runs AFTER the frame function's writes: on the user's Mac 'upd (own animation frame) 0.60 ms a frame' (report 21:47).
Now: pxSoon(key, fn) queues the call for the next full frame's read phase (pxReadPhase, first thing in the frame, before the frame
function writes), where the boxes are usually still clean from the last frame; one call per key a frame (the same 20 a second, once a
second, once a frame). When no full frame ran in the last 250 ms (the idle frame, a hidden window) or a call waited longer than
300 ms, it runs at once as before. Same drawings, same fade, same window rescue; at most one frame earlier or later.
Switch: UI.pxRead=false (as before: every call at once; lfCtlFade in its own animation frame).
Re-runnable:  python3 tools/perf/px/px2e_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2e)' in s:
    print('already in'); sys.exit(0)
for nm in ('pxSoon', 'PXQ'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
EDITS = [
    ("setInterval(ufScTick,50);\n",
     "setInterval(()=>{if(window.pxSoon)window.pxSoon('ufsc',ufScTick);else ufScTick()},50);/* task PX 2e: in the frame's read phase */\n"),
    ("addEventListener('resize',()=>setTimeout(ovReach,60));setInterval(ovReach,1000);",
     "addEventListener('resize',()=>setTimeout(ovReach,60));setInterval(()=>{if(window.pxSoon)window.pxSoon('ovr',ovReach);else ovReach()},1000);"),
    ("document.addEventListener('pointermove',e=>{ev=e;if(!raf)raf=requestAnimationFrame(upd)},{passive:true});",
     "document.addEventListener('pointermove',e=>{ev=e;if(window.pxSoon&&window.pxSoon('lfcf',upd,1))return;if(!raf)raf=requestAnimationFrame(upd)},{passive:true});"),
]
for a, b in EDITS:
    assert s.count(a) == 1, 'anchor moved: ' + a[:70]
for need in ("function ufScTick(){try{if(document.hidden||UI.w9pf===false)return;",
             "function ovReach(){const vw=innerWidth,vh=innerHeight;",
             "(function lfCtlFade(){",
             "function pxReadPhase(now){if(PXR.q.size){"):
    assert s.count(need) == 1, 'anchor moved: ' + need[:60]
for a, b in EDITS:
    s = s.replace(a, b, 1)
a = "{const _st=pxStat;pxStat=function(){const r=_st();r.reads=PXR.reads;r.late=PXR.late;return r};PX_HOOKS.stat=pxStat}\n"
assert s.count(a) == 1, 'anchor: end of PX 2c'
blk = r"""/* ===== (task PX 2e) three box reads move to the frame's read phase (see tools/perf/px/px2e_edit.py): the pans' scopes (ufScTick, 20 a
   second), the windows' reach check (ovReach, once a second) and the Controls button's fade (lfCtlFade, per pointer move) read boxes
   first thing in the next full frame, before the frame function writes, instead of forcing a style and layout pass of their own.
   pxSoon(key,fn[,ok]) -> true when queued; with no full frame in the last 250 ms it runs fn at once (or, with ok, leaves it to the
   caller). UI.pxRead=false = as before. ===== */
const PXQ={m:new Map(),last:-1e9,ran:0,now:0};
function pxSoon(k,fn,ok){const t=performance.now();
  if((typeof UI!=='undefined'&&UI.pxRead===false)||document.hidden||t-PXQ.last>250){if(ok)return false;PXQ.now++;fn();return true}
  const q=PXQ.m.get(k);if(q){if(t-q.t>300){PXQ.m.delete(k);PXQ.now++;fn();return true}q.fn=fn;return true}
  PXQ.m.set(k,{fn,t});return true}
window.pxSoon=pxSoon;
{const _rp=pxReadPhase;pxReadPhase=function(now){PXQ.last=performance.now();_rp.apply(this,arguments);if(PXQ.m.size){const L=[...PXQ.m.values()];PXQ.m.clear();
    for(const q of L){PXQ.ran++;try{q.fn()}catch(e){console.error('task PX 2e',e)}}}}}
{const _st=pxStat;pxStat=function(){const r=_st();r.soon=PXQ.ran;r.soonNow=PXQ.now;return r};PX_HOOKS.stat=pxStat}
"""
s = s.replace(a, a + blk, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
