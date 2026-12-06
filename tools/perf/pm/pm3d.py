#!/usr/bin/env python3
"""Task PM 3d: no forced layouts and fewer page searches in the mixer's meter pass. Re-runnable edit of index.html, asserted anchors.
python3 tools/perf/pm/pm3d.py [index.html]
- INM.hpx (the height of a fader meter or a header meter box, for the RMS veil and the header bar steps) read clientHeight
  about every 60 frames, right after the mixer wrote the meters' clip paths: every such read forced a style recalc and
  layout of the page. Now one shared ResizeObserver keeps the height (read in its callback, where layout is clean), so
  the value is the same clientHeight, only fresh as soon as the box changes; the first read of a new element stays.
- mxsTick searched the window for the master's Stereo box ('.mxme .mxco') on every pass and INX.show searched that box
  for its header and LOW label: now kept (pm4Q) and looked up again only when the kept element left the page.
UI.pm3d===false: the old reads."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag):
    global s
    if new in s: print(tag, 'already applied'); return
    assert s.count(old) == 1, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')

rep("hpx(el){/* an element's height in CSS px, read again about every 60 frames (a read can cost a layout) */if(el._hf==null||FRN-el._hf>60||FRN<el._hf){el._hf=FRN;el._hp=el.clientHeight}return el._hp}",
    "hpx(el){/* an element's height in CSS px, read again about every 60 frames (a read can cost a layout) */if(UI.pm3d!==false&&typeof ResizeObserver==='function')return pm3dH(el);/* task PM 3d */if(el._hf==null||FRN-el._hf>60||FRN<el._hf){el._hf=FRN;el._hp=el.clientHeight}return el._hp}",
    'PM3D hpx')
rep("if(o.mCorr){const me=w.querySelector('.mxme .mxco');",
    "if(o.mCorr){const me=UI.pm3d===false?w.querySelector('.mxme .mxco'):pm4Q(w,'_pm3dCo','.mxme .mxco');/* task PM 3d */",
    'PM3D mxsTick')
rep("show(me,a,b,n){const h=me.querySelector('.mxmh');if(!h)return;let e=h.querySelector('.inlo');",
    "show(me,a,b,n){const h=UI.pm3d===false?me.querySelector('.mxmh'):pm4Q(me,'_pm3dH','.mxmh');if(!h)return;let e=UI.pm3d===false?h.querySelector('.inlo'):pm4Q(h,'_pm3dLo','.inlo');/* task PM 3d */",
    'PM3D INX.show')
HELP = ("/* ===== task PM 3d (lane PM): meter box heights from one ResizeObserver (read in its callback, where layout is clean) instead of\n"
  "   a clientHeight read every 60 frames that forced a layout in the middle of the meter pass (tools/perf/pm/pm3d.py).\n"
  "   PM3D.r counts the reads outside the observer (first sight of an element), PM3D.o the observer's updates. ===== */\n"
  "const PM3D={r:0,o:0,ro:null};\n"
  "function pm3dH(el){if(el._pm3dO!==1){if(!PM3D.ro)PM3D.ro=new ResizeObserver(es=>{for(const e of es){const t=e.target;if(!t.isConnected){PM3D.ro.unobserve(t);t._pm3dO=0;continue}t._hp=t.clientHeight;PM3D.o++}});\n"
  "    el._pm3dO=1;el._hp=el.clientHeight;PM3D.r++;PM3D.ro.observe(el)}return el._hp}\n"
  "/* ===== end of task PM 3d ===== */\n")
ANCH = "function drawMixer(){const w=$('#mixWin');"
if 'function pm3dH(' in s: print('PM3D helpers already applied')
else:
    assert s.count(ANCH) == 1; s = s.replace(ANCH, HELP + ANCH); print('PM3D helpers applied')
open(F, 'w', encoding='utf-8').write(s)
