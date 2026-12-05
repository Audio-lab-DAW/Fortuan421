#!/usr/bin/env python3
"""Task PX 1a (the frame scheduler, step 1): the idle frame.
Before: with nothing playing and nobody touching the app, every screen frame still ran the whole frame function (the mixer's
strips, the automation scan, the meters, the visualisers' gates, the floating glass, about forty wrappers deep): at 240 Hz
that is 240 times a second for a picture that does not change.
Now `PXF` (the start of the page's frame scheduler) asks one cheap question a frame: is the app at rest? At rest = not
playing, no held note, nothing asked to be redrawn (`dirty`), no drag, no smooth zoom, no modulators, the master level silent
and no mouse, key, wheel, controller or script input for 3 s. At rest a frame only keeps the frame counters, the frame rate
measure and the logo's own 30-a-second animation (hxTick, as before) going; every 400 ms four full frames run (four, so
every "every 2nd / 4th frame" part of the mixer gets its turn), so anything that changed by itself still shows within
400 ms, and anything that wakes the app (input, MIDI, AudioLab.run, a redraw request, sound) brings the full rate back at once.
Other lanes: PX_HOOKS.busy.push(fn) keeps the full rate while fn(now) is true; PX_HOOKS.wake() wakes it for 3 s;
window.PX_HOOKS.stat() = {idle, full, skipped, share} without waking it.
Switch: UI.pxIdle=false (always full frames, as before). Re-runnable:  python3 tools/perf/px/px1a_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 1a)' in s:
    print('already in'); sys.exit(0)
for nm in ('PXF', 'PX_HOOKS', 'pxWake', 'pxRest', 'pxStat'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
# what the block leans on must still be there, by these names
for need in ('function frame0(now){if(EXFZ){cpuFrame(0);return}fpsTrack(now);', 'LFR=now;FRN++;paTick(now);', 'if(now-LATM>=33){LATM=now;if(!calm)drawAtom(performance.now());hxTick()}',
             'let LACT=0,LINT=0,LG30=0,LM30=0,LHIT=-9,LWH=0;', 'let FRN=0,LFR=0,SUBPX=0,SUBAP=0,LVZ=0,LATM=0;', 'const MT2={l:-90,r:-90,', 'function ctlMsg(d,data){', 'run(code){return eval(code)}',
             'let SZraf=0,', 'let md=null,pinch=null;', 'let ad=null,', 'const GVX={run:null,'):
    assert s.count(need) == 1, 'anchor moved: ' + need
# the app's names (frame0, dirty, play ...) live inside the main script's one big block: the new code goes at that block's end
a = "\n}\n\n{const u=document.querySelector('#bUndo'),g=u&&u.parentElement,t=document.getElementById('ptabs');if(g&&t)t.appendChild(g)}"
assert s.count(a) == 1, 'anchor end of the main block'
blk = r"""/* ===== (task PX 1a) the frame scheduler, step 1: the idle frame (see tools/perf/px/px1a_edit.py). At rest (not playing, no held note, nothing
   to redraw, silent, no input for 3 s) a frame keeps only the counters and the logo's animation going; four full frames every 400 ms; any
   input, MIDI, script call, redraw request or sound brings the full rate back at once. UI.pxIdle=false = every frame in full, as before. ===== */
const PXF={rest:3000,beat:400,burst:4,left:0,hb:0,loud:0,wake:0,mods:false,idle:false,full:0,skip:0};
const PX_HOOKS={busy:[],wake:pxWake,stat:pxStat};window.PX_HOOKS=PX_HOOKS;/* window.PX_HOOKS.stat() reads the numbers without waking the app (AudioLab.run wakes it) */
function pxWake(){PXF.wake=performance.now()}
function pxRest(now){if(dirty||play.on||LIVE.size||EXFZ||PXF.mods||SZraf||md||ad||GVX.run||UI.pxIdle===false)return false;
  const r=PXF.rest;if(now-LACT<r||now-LINT<r||now-PXF.wake<r||now-PXF.loud<r)return false;
  for(const f of PX_HOOKS.busy){try{if(f(now))return false}catch(e){}}return true}
function pxStat(){const n=PXF.full+PXF.skip;return{idle:PXF.idle,full:PXF.full,skipped:PXF.skip,share:n?PXF.skip/n:0}}
{const _f0=frame0;frame0=function(now){
  if(PXF.left>0)PXF.left--;
  else if(pxRest(now)){if(now-PXF.hb<PXF.beat&&now>=PXF.hb){/* the idle frame */PXF.idle=true;PXF.skip++;FRN+=4;fpsTrack(now);if(now-LATM>=33){LATM=now;hxTick()}cpuFrame(0);return}
    PXF.hb=now;PXF.left=PXF.burst-1}
  else{PXF.hb=now;if(PXF.idle){PXF.idle=false;PXF.left=PXF.burst-1}}
  PXF.full++;const r=_f0.apply(this,arguments);
  if(MT2.l>-80||MT2.r>-80)PXF.loud=now;PXF.mods=S.tracks.some(t=>t.mods&&t.mods.length);return r}}
{const _cm=ctlMsg;ctlMsg=function(){PXF.wake=performance.now();return _cm.apply(this,arguments)}}
try{const _run=AudioLab.run;AudioLab.run=function(code){PXF.wake=performance.now();return _run.call(this,code)}}catch(e){console.error('task PX 1a',e)}
for(const ev of['keyup','input','change','dragover','drop','touchstart','resize','focus'])addEventListener(ev,pxWake,{passive:true,capture:true});
document.addEventListener('visibilitychange',pxWake);
"""
s = s.replace(a, "\n" + blk + a[1:], 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
