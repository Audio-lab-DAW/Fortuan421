#!/usr/bin/env python3
"""Task PM 4a: queries a frame that find the same element every time. Re-runnable edit of index.html with asserted anchors.
python3 tools/perf/pm/pm4a.py [index.html]
- lfMvInit (the Map strip's analysers, every animation frame) searched the whole page for '#mapw .cv' BEFORE it looked
  whether it was already built (LFMV.el); now it returns first when built (same result: built = it returned anyway);
- drawMixer and inmVis looked up the mixer's strip row (.mxs) on every pass, inlMx its master box and canvas: now kept
  on the mixer window (pm4Mxs) and looked up again only when the kept element left the page (renderMixer builds a new
  row) or is no longer inside the window.
Nothing drawn changes: the same elements are used. UI.pm4a===false queries every pass as before."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag):
    global s
    if new in s: print(tag, 'already applied'); return
    assert s.count(old) == 1, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')

rep("function lfMvInit(){const cv=document.querySelector('#mapw .cv');if(!cv||LFMV.el)return;",
    "function lfMvInit(){if(LFMV.el)return;/* task PM 4a: built: no page search a frame */const cv=document.querySelector('#mapw .cv');if(!cv)return;",
    'PM4A lfMvInit')
rep("function drawMixer(){const w=$('#mixWin');if(!w||w.hidden||!MXV)return;if(FRN%2)return;{const ms=w.querySelector('.mxs');if(ms&&ms.classList.contains('nobgm'))",
    "function drawMixer(){const w=$('#mixWin');if(!w||w.hidden||!MXV)return;if(FRN%2)return;{const ms=pm4Mxs(w);/* task PM 4a */if(ms&&ms.classList.contains('nobgm'))",
    'PM4A drawMixer row')
rep("msr=ltA?true:(()=>{const ms=w.querySelector('.mxs');return ms?ms.getBoundingClientRect():null})();",
    "msr=ltA?true:(()=>{const ms=pm4Mxs(w);return ms?ms.getBoundingClientRect():null})();",
    'PM4A drawMixer msr')
rep("if(PM3A.rest){PM3A.vis++;return null}/* task PM 3b */const ms=w.querySelector('.mxs');if(!ms)return null;",
    "if(PM3A.rest){PM3A.vis++;return null}/* task PM 3b */const ms=pm4Mxs(w);/* task PM 4a */if(!ms)return null;",
    'PM4A inmVis')
rep("function inlMx(){const w=document.getElementById('mixWin');if(!w||w.hidden)return;const tg=w.querySelector('.mxme .mxtg');if(!tg)return;let cv=tg.querySelector('canvas.inlh');",
    "function inlMx(){const w=document.getElementById('mixWin');if(!w||w.hidden)return;const tg=pm4Q(w,'_pm4tg','.mxme .mxtg');if(!tg)return;let cv=pm4Q(tg,'_pm4cv','canvas.inlh');/* task PM 4a: kept */",
    'PM4A inlMx')
HELP = ("/* ===== task PM 4a (lane PM): an element a tick needs every pass, kept on its parent and looked up again only when it left\n"
  "   the page or the parent (tools/perf/pm/pm4a.py). PM4A.q counts the real lookups (for the test). ===== */\n"
  "const PM4A={q:0};\n"
  "function pm4Q(p,k,sel){let e=p[k];if(UI.pm4a===false||!e||!e.isConnected||!p.contains(e)){e=p.querySelector(sel);p[k]=e;PM4A.q++}return e}\n"
  "function pm4Mxs(w){return pm4Q(w,'_pm4ms','.mxs')}\n"
  "/* ===== end of task PM 4a ===== */\n")
ANCH = "function drawMixer(){const w=$('#mixWin');"
if 'function pm4Q(' in s: print('PM4A helpers already applied')
else:
    assert s.count(ANCH) == 1; s = s.replace(ANCH, HELP + ANCH); print('PM4A helpers applied')
open(F, 'w', encoding='utf-8').write(s)
