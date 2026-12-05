#!/usr/bin/env python3
"""Task PX 1b (the frame scheduler, step 2): the other loops follow the idle frame.
Before: PX 1a let the frame function rest, but two loops with their own requestAnimationFrame still ran every screen frame at
rest: lfMvTick (the Map strip's analysers, about 0.34 ms a frame idle in the cloud) and s1Loop (the device strip's width field
and pan marker). At rest (silent, no input, nothing to redraw) what they show cannot change.
Now: `pxDecide(now)` makes the frame's rest decision once per frame (cached by the frame's time stamp, so every loop of that
frame gets the same answer, whichever runs first); frame0, lfMvTick and s1Loop skip a rest frame and keep their loop going.
The four full frames every 400 ms still run all three. Also smStill (the logo's reduced-motion question, asked twice a frame)
keeps one MediaQueryList instead of building a new one each call (same answer, it is live).
Nothing changes while playing or touched. Switch: UI.pxIdle=false (as before PX 1a).
Re-runnable:  python3 tools/perf/px/px1b_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 1b)' in s:
    print('already in'); sys.exit(0)
for nm in ('pxDecide',):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
for need in ('function lfMvTick(now){requestAnimationFrame(lfMvTick);', 'function s1Loop(now){requestAnimationFrame(s1Loop);',
             "function smStill(){let r=false;try{r=matchMedia('(prefers-reduced-motion: reduce)').matches}catch(e){}try{if(typeof aoStill==='function'&&aoStill())r=true}catch(e){}return r}"):
    assert s.count(need) == 1, 'anchor moved: ' + need
old = """{const _f0=frame0;frame0=function(now){
  if(PXF.left>0)PXF.left--;
  else if(pxRest(now)){if(now-PXF.hb<PXF.beat&&now>=PXF.hb){/* the idle frame */PXF.idle=true;PXF.skip++;FRN+=4;fpsTrack(now);if(now-LATM>=33){LATM=now;hxTick()}cpuFrame(0);return}
    PXF.hb=now;PXF.left=PXF.burst-1}
  else{PXF.hb=now;if(PXF.idle){PXF.idle=false;PXF.left=PXF.burst-1}}
  PXF.full++;"""
assert s.count(old) == 1, 'anchor: the PX 1a frame0 wrapper'
new = """/* (task PX 1b) the rest decision once per frame, shared by every loop of that frame (see tools/perf/px/px1b_edit.py) */
function pxDecide(now){if(PXF.dt===now)return PXF.dv;PXF.dt=now;let v=false;
  if(PXF.left>0)PXF.left--;
  else if(pxRest(now)){if(now-PXF.hb<PXF.beat&&now>=PXF.hb)v=true;else{PXF.hb=now;PXF.left=PXF.burst-1}}
  else{PXF.hb=now;if(PXF.idle){PXF.idle=false;PXF.left=PXF.burst-1}}
  return PXF.dv=v}
{const _f0=frame0;frame0=function(now){
  if(pxDecide(now)){/* the idle frame */PXF.idle=true;PXF.skip++;FRN+=4;fpsTrack(now);if(now-LATM>=33){LATM=now;hxTick()}cpuFrame(0);return}
  PXF.full++;"""
s = s.replace(old, new, 1)
st = "return{idle:PXF.idle,full:PXF.full,skipped:PXF.skip,share:n?PXF.skip/n:0}}"
assert s.count(st) == 1, 'anchor: pxStat'
s = s.replace(st, "return{idle:PXF.idle,full:PXF.full,skipped:PXF.skip,share:n?PXF.skip/n:0,loops:PXF.gs|0}}", 1)
a = "document.addEventListener('visibilitychange',pxWake);\n"
assert s.count(a) == 1, 'anchor: end of PX 1a'
blk = r"""/* ===== (task PX 1b) the frame scheduler, step 2: the Map strip's analysers (lfMvTick) and the device strip's width field (s1Loop) rest
   with the frame function: on a rest frame they only keep their loop going. smStill keeps one live MediaQueryList. ===== */
PXF.dt=-1;PXF.dv=false;PXF.gs=0;
/* the wrappers ask for the next frame through the shared name (not their own), so a later wrapper (the recorder's ltpWN) stays in the loop */
{const _l=lfMvTick;lfMvTick=function(now){if(typeof now==='number'&&pxDecide(now)){PXF.gs++;requestAnimationFrame(lfMvTick);return}return _l.apply(this,arguments)};try{Object.defineProperty(lfMvTick,'name',{value:'lfMvTick'})}catch(e){}}
{const _l=s1Loop;s1Loop=function(now){if(typeof now==='number'&&pxDecide(now)){PXF.gs++;requestAnimationFrame(s1Loop);return}return _l.apply(this,arguments)};try{Object.defineProperty(s1Loop,'name',{value:'s1Loop'})}catch(e){}}
{let mq=null;try{mq=matchMedia('(prefers-reduced-motion: reduce)')}catch(e){}
 if(mq)smStill=function smStill(){let r=!!mq.matches;try{if(typeof aoStill==='function'&&aoStill())r=true}catch(e){}return r}}
"""
s = s.replace(a, a + blk, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
