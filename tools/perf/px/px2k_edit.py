#!/usr/bin/env python3
"""Task PX 2k (style): no 0.01 ms CSS transitions on what the frame writes, when Animations are off.
With Animations off (the glass level 'zero', and what a machine without a graphics card starts with) the rule
'body.fxstill *{transition-duration:.01ms}' gives EVERY element a transition of every property (transition-property's
initial value is 'all'), so each per-frame write starts a CSS transition: the header meters' bars (height, box-shadow, bottom),
the arrangement's SUBPX transform, the time display's background, the Play button's glow (filter), the time flag (left):
about 80 transitions a second in the cloud at 4 fps, one set per frame at 240 Hz, each an animation object, a
transitionrun/transitionend event through the page's listeners and, for transform and filter, a compositor animation.
None of these elements has a transition of its own (with Animations on none of them starts one), so 'none' looks the same.
Switch: UI.pxTr=false, then pxTrSync(). Re-runnable:  python3 tools/perf/px/px2k_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2k)' in s:
    print('already in'); sys.exit(0)
assert not re.search(r'(function|const|let|var) pxTrSync\b', s), 'pxTrSync already defined'
assert s.count('body.fxstill *:not(#splash):not(#splash *),body.fxstill *:not(#splash):not(#splash *)::before,body.fxstill *:not(#splash):not(#splash *)::after{animation-duration:.01ms!important;animation-delay:0s!important;animation-iteration-count:1!important;transition-duration:.01ms!important;transition-delay:0s!important}') == 1, 'the fxstill rule changed'
assert '.vm i b{position:absolute' in s, 'the header meter bars are no longer .vm i b'
a = 'try{pxCabSync()}catch(e){console.error("task PX 2b",e)}\n'
assert s.count(a) == 1, 'anchor end of the task PX 2b block'
blk = r"""/* ===== (task PX 2k) Animations off: no 0.01 ms CSS transition on what the frame writes (see tools/perf/px/px2k_edit.py). The fxstill rule
   gives every element a transition of every property; the meters' bars, the arrangement's transform, the time display, the Play button's glow
   and the time flag change each frame and have no transition of their own, so they start a transition (and its events) each frame. Same look.
   UI.pxTr=false = as before. ===== */
{const st=document.createElement('style');st.textContent='body.pxtr.fxstill :is(canvas,.vm i>b,.vm i>u,.lcd,#bPlay,#phFlag):not(#splash):not(#splash *){transition:none!important}';document.head.appendChild(st)}
function pxTrSync(){const on=!(typeof UI!=='undefined'&&UI.pxTr===false),b=document.body;if(b.classList.contains('pxtr')!==on)b.classList.toggle('pxtr',on)}
try{pxTrSync()}catch(e){console.error("task PX 2k",e)}
"""
s = s.replace(a, a + blk, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
