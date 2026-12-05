#!/usr/bin/env python3
"""Task PX 2c (the frame scheduler, step 3): the frame's read phase.
Before: ltOP(el) (lane J's cached el.offsetParent) read the box again inside the frame whenever its 250 ms had passed; for the devices
panel's glass (dvgTick, called from glfTick in the middle of the frame, after meters, clocks and mixer wrote to the page) that read
forced a whole-page layout (and style) about 4 times a second: style_trace.py row 'FORCED layout ltOP < dvgTick < glfTick'.
Now: a stale entry keeps its last value for the rest of that frame and is read again at the START of the next full frame (the read
phase, before the frame function writes anything), when the page's layout is normally still clean from the last frame. Other lanes can
add their own reads to the phase: PX_HOOKS.read.push(fn) (fn(now) runs first in every full frame; reads only, no writes).
An entry older than 1 s (no full frame came) is read at once, as before. Canvases keep lane J's IntersectionObserver path.
Same values (one frame later at most, within the same 250 ms rule), same pixels. Switch: UI.pxRead=false (as before).
Re-runnable:  python3 tools/perf/px/px2c_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2c)' in s:
    print('already in'); sys.exit(0)
for nm in ('pxReadPhase', 'PXR'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
for need in ('function ltOP(el){const n=performance.now();let c=LTOP.get(el);if(!c||n-c.t>250||n<c.t){c={t:n,v:el.offsetParent};LTOP.set(el,c)}return c.v}',
             "fo=fi&&(typeof ltOP==='function'?ltOP(fi):fi.offsetParent)"):
    assert s.count(need) == 1, 'anchor moved: ' + need[:60]
old = "  PXF.full++;const r=_f0.apply(this,arguments);"
assert s.count(old) == 1, 'anchor: the PX 1a/1b frame0 wrapper'
s = s.replace(old, "  PXF.full++;pxReadPhase(now);const r=_f0.apply(this,arguments);", 1)
o2 = "const PX_HOOKS={busy:[],wake:pxWake,stat:pxStat};"
assert s.count(o2) == 1, 'anchor: PX_HOOKS'
s = s.replace(o2, "const PX_HOOKS={busy:[],read:[],wake:pxWake,stat:pxStat};", 1)
a = "try{pxCabSync()}catch(e){console.error(\"task PX 2b\",e)}\n"
assert s.count(a) == 1, 'anchor: end of PX 2b'
blk = r"""/* ===== (task PX 2c) the frame scheduler, step 3: the frame's read phase (see tools/perf/px/px2c_edit.py). A stale ltOP entry (other than a
   canvas) keeps its value for the rest of the frame and is read again first thing in the next full frame, before anything writes, so
   the devices panel's glass no longer forces a page layout 4 times a second. PX_HOOKS.read: reads other areas want there. ===== */
const PXR={q:new Set(),reads:0,late:0,now:0};
function pxReadPhase(now){if(PXR.q.size){const t=performance.now();for(const el of PXR.q){LTOP.set(el,{t,v:el.offsetParent});PXR.reads++}PXR.q.clear()}
  for(const f of PX_HOOKS.read){try{f(now)}catch(e){}}}
{const _op=ltOP;ltOP=function(el){if(el&&el.tagName!=='CANVAS'&&!(typeof UI!=='undefined'&&UI.pxRead===false)){const c=LTOP.get(el),n=performance.now();
    if(c&&n>=c.t&&n-c.t>250&&n-c.t<1000){PXR.q.add(el);PXR.late++;return c.v}}
  return _op(el)}}
{const _st=pxStat;pxStat=function(){const r=_st();r.reads=PXR.reads;r.late=PXR.late;return r};PX_HOOKS.stat=pxStat}
"""
s = s.replace(a, a + blk, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
