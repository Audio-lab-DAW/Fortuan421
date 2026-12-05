#!/usr/bin/env python3
"""Task PX 2b (paint): the mixer's cables on their own layer.
Found with a Chromium trace of the app at rest: the cables' direction dots move 30 times a second (lane J's ltCdTick), and
the cable drawing (svg.cabs) was painted into the same layer as the mixer under it, so every step rastered the mixer's strips
under every cable again. Now the cable drawing is its own compositor layer (will-change:transform): a step rasters only the
thin cable layer; the mixer under it is left alone. Same pixels (compared by screenshot).
Switch: UI.pxCab=false, then pxCabSync() (or a restart). Re-runnable:  python3 tools/perf/px/px2b_edit.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PX 2b)' in s:
    print('already in'); sys.exit(0)
assert not re.search(r'(function|const|let|var) pxCabSync\b', s), 'pxCabSync already defined'
assert s.count('#mixWin svg.cabs{position:absolute;left:0;top:0;pointer-events:none;overflow:visible;z-index:6}') == 1, 'the cable drawing is no longer a positioned layer with z-index 6'
assert 'svg.cabs{will-change' not in s and 'svg.cabs{transform' not in s, 'somebody else already layers the cables'
a = "document.addEventListener('visibilitychange',pxWake);\n"
assert s.count(a) == 1, 'anchor end of the task PX 1a block'
blk = r"""/* ===== (task PX 2b) the mixer's cables on their own compositor layer: the dots' 30 steps a second no longer raster the mixer under them
   again (see tools/perf/px/px2b_edit.py). Same pixels. UI.pxCab=false = one layer with the mixer, as before. ===== */
{const st=document.createElement('style');st.textContent='body.pxcab #mixWin svg.cabs{will-change:transform}';document.head.appendChild(st)}
function pxCabSync(){const on=!(typeof UI!=='undefined'&&UI.pxCab===false),b=document.body;if(b.classList.contains('pxcab')!==on)b.classList.toggle('pxcab',on)}
try{pxCabSync()}catch(e){console.error("task PX 2b",e)}
"""
s = s.replace(a, a + blk, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
