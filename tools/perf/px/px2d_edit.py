#!/usr/bin/env python3
"""Task PX 2d: no page layout a frame while Settings is open.
Before: the Settings window's frame loop (setLoop) calls AB2.tick (task AB2's About card drawing) every frame. Since task FB the card
shows the Fortuan mark instead (class fbmOn on #setNav .navAtom hides AB2's canvas.nab with display:none), so AB2's measure() finds a
canvas 0 px wide, returns false and leaves its 'dirty' flag set: every frame it reads clientWidth and getBoundingClientRect after the
frame's writes and forces a whole-page layout (style_trace.py --settings: 'FORCED layout measure < tick < setLoop', 24 ms a second in
the cloud at 4k), and draws nothing (AB2.n.bg stays 0).
Now: while the card carries the mark (fbmOn), AB2.tick returns at once (a class check, no layout read). Without the mark AB2 runs as
before (its dirty flag is still set, so it measures on its first frame). Same pixels: the hidden canvas was never drawn.
Switch: UI.pxSetCard=false (as before).
Re-runnable:  python3 tools/perf/px/px2d_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2d)' in s:
    print('already in'); sys.exit(0)
for nm in ('pxSetCard',):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
for need in ("try{if(!AB2.kind())AB2.open();AB2.tick(now)}catch(e){console.error('AudioLab menu card'",
             "const card=()=>document.querySelector('#setNav .navAtom')",
             "function measure(){const el=card(),bg=el&&el.querySelector('canvas.nab')",
             "#setNav .navAtom.fbmOn>canvas.nab{display:none!important}",
             "el.classList.add('fbmOn')"):
    assert s.count(need) == 1, 'anchor moved: ' + need[:60]
a = "try{pxCabSync()}catch(e){console.error(\"task PX 2b\",e)}\n"
assert s.count(a) == 1, 'anchor: end of PX 2b'
blk = r"""/* ===== (task PX 2d) no page layout a frame while Settings is open (see tools/perf/px/px2d_edit.py): the About card shows the Fortuan
   mark (fbmOn hides AB2's canvas), so AB2.tick, which measured that 0 px canvas every frame and drew nothing, now returns at once. ===== */
const pxSetCard={skips:0};
{const _t=AB2.tick;AB2.tick=function(now){if(!(typeof UI!=='undefined'&&UI.pxSetCard===false)){const el=document.querySelector('#setNav .navAtom');
    if(el&&el.classList.contains('fbmOn')){pxSetCard.skips++;return}}return _t.apply(this,arguments)}}
"""
s = s.replace(a, a + blk, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
