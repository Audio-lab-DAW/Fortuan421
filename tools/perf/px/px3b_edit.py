#!/usr/bin/env python3
"""Task PX 3b (DRAFT, NOT APPLIED, run 14): the Play button's beat glow without a 'filter' written every frame.
Run 15 (6 Dec 14:20 UTC): restarts fixed: a pulse is new when its start time (page clock - dt: the AudioContext may be suspended while 421Thalamus plays) moved by more than 100 ms
(beats, kicks and count-in clicks are further apart), not when i rose by .02 (clock jitter); the animation is placed with
currentTime = dt (the frame's own clock), not a back-dated startTime (performance.now vs the timeline: the lag).
Measured run 15 (style_trace --settings, cloud 4k, follow off, ms a second, Layerize ms each): alone vs main: Layerize 12.5 ->
12.6 ms each (meters still trigger it); with px2h + px2j: 2h+2j 8.1 -> 3b 6.3 / 7.1 ms each, but Commit 20 -> 22 / 25 ms each (the
arrangement canvas copied by software compositing); with #arr hidden: Commit 12.8 -> 13.4 ms each (no growth), Layerize 10.1 -> 9.0
(noisy); main thread total within noise. Kept unapplied (no measurable gain alone): apply with px2h + px2j once Center follow
stops writing a transform each frame (PA 1b). Check: tools/perf/px/px3b_test.py (8/8 on the edited page).
Found (layerize_bisect, cloud 4k, follow off, with 3a + px2h + px2j): playGlow wrote #bPlay's inline filter (brightness, saturate)
on every frame of the ~0.2 s after each beat; a changing filter makes Chromium redo its layer list each commit (knocked out:
Layerize 6.4 -> 2.3 ms a commit).
Now: the filter part of the pulse is ONE Web Animation per beat (pxGlowF): started when the pulse rises (a beat, or a kick in
kick mode), back-dated to the pulse's start, keyframes sampled from the same curve i = acc * exp(-t / 45 ms) (brightness 1 + .55 i,
saturate 1 + .3 i), ending at the identity after 260 ms (the old value had rounded to 0.00 by then). The box-shadow part is
unchanged (paint only). Stop: cancelled, as before the inline filter is ''. Switch: UI.pxGlow=false (as before).
Re-runnable:  python3 tools/perf/px/px3b_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 3b)' in s:
    print('already in'); sys.exit(0)
for nm in ('pxGlowF', 'PXGL'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
A1 = "  b.style.filter=`brightness(${(1+.55*i).toFixed(2)}) saturate(${(1+.3*i).toFixed(2)})`}"
B1 = "  if(UI.pxGlow!==false&&pxGlowF(b,performance.now()/1e3-dt,dt,acc))return;/* task PX 3b */b.style.filter=`brightness(${(1+.55*i).toFixed(2)}) saturate(${(1+.3*i).toFixed(2)})`}"
A2 = "function playGlow(){const b=$('#bPlay');if(!play.on){if(b.style.boxShadow){b.style.boxShadow='';b.style.filter='';b.style.background=''}return}"
B2 = "function playGlow(){const b=$('#bPlay');if(!play.on){if(PXGL.a||PXGL.st>-1e9)pxGlowF(b,0,1,0,1);if(b.style.boxShadow){b.style.boxShadow='';b.style.filter='';b.style.background=''}return}"
for a in (A1, A2):
    assert s.count(a) == 1, 'anchor moved: ' + a[:70]
s = s.replace(A1, B1, 1).replace(A2, B2, 1)
a = "/* the travel ended (Stop, a follow mode that holds the playhead, count-in): end both animations"
assert s.count(a) == 1, 'anchor: PX 3a'
blk = r"""/* ===== (task PX 3b) the Play button's beat glow: the filter part as one Web Animation per beat, not a filter written each frame
   (see tools/perf/px/px3b_edit.py). pxGlowF(b, pulse start s on the page clock, dt, acc[, stop]) -> true = the animation shows the filter. ===== */
const PXGL={a:null,st:-1e9,starts:0,T:[0,.015,.03,.045,.065,.09,.12,.16,.21,.26]};
function pxGlowF(b,st,dt,acc,stop){
  if(stop||!b.animate){if(PXGL.a){try{PXGL.a.cancel()}catch(e){}PXGL.a=null}PXGL.st=-1e9;return false}
  if(Math.abs(st-PXGL.st)>.1){PXGL.st=st;if(PXGL.a){try{PXGL.a.cancel()}catch(e){}PXGL.a=null}
    if(b.style.filter)b.style.filter='';
    if(!(acc>0)||!(dt>=0)||dt>=.26)return true;
    const K=PXGL.T.map((t,k,T)=>{const v=k===T.length-1?0:acc*Math.exp(-t/.045);return{offset:t/.26,filter:'brightness('+(1+.55*v).toFixed(3)+') saturate('+(1+.3*v).toFixed(3)+')'}});
    try{const A=b.animate(K,{duration:260,easing:'linear'});A.currentTime=dt*1000;PXGL.a=A;PXGL.starts++;A.onfinish=()=>{if(PXGL.a===A)PXGL.a=null}}catch(e){PXGL.st=-1e9;return false}}
  return true}
"""
s = s.replace(a, blk + a, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
