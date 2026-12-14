#!/usr/bin/env python3
"""Task PCA (14 Dec 2026, Ilja: "check all the connections ... as direct and simple as possible, lowest latency").
Small safe win from the parameter connections audit (docs/perf/connections-audit.md):
three value paths that run many times a second repainted EVERY control in the page (paintAll(document), ~8 ms at the
Heavy song headless) when one value moved:
  - automation of a part 421Thalamus does not play itself (macros, VST3) while 421Thalamus plays (task PW 4b slow branch), 30/s;
  - knob clip envelopes ('e:' keys, task MLF mlTick) when the device panel is closed, 15/s;
  - page modulators (modTick) when the device panel is closed, every 2nd frame.
pcaPaint(root) repaints only controls whose value differs from the value they were last drawn with (el._mglV, kept by
task MGL's paintCtl wrapper; the same test mglPaintAuto uses). Same pictures, same controller feedback.
UI.pcaPaint=false = as before. Idempotent: python3 tools/edits/pca/pca_edit.py [index.html]"""
import sys, os
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()

def rep(a, b):
    global s
    if b in s: return
    assert s.count(a) == 1, (a[:90], s.count(a)); s = s.replace(a, b)

BLOCK = ("/* ===== task PCA (Ilja, 14 Dec 2026: parameter connections audit, docs/perf/connections-audit.md): value paths repaint only the\n"
         "   controls whose value changed. pcaPaint(root) = paintAll(root) for controls whose value differs from what they show (el._mglV, kept by\n"
         "   task MGL's paintCtl wrapper). Used by PW 4b's slow branch, mlTick and modTick. UI.pcaPaint=false = paintAll as before. ===== */\n"
         "const PCA={n:0,seen:0};\n"
         "function pcaPaint(root){root=root||document;let off=false;try{off=UI.pcaPaint===false}catch(e){}if(off){paintAll(root);return}\n"
         "  for(const el of root.querySelectorAll('[data-c]')){PCA.seen++;const C=CT.get(el.dataset.c);if(!C)continue;let v;try{v=C.get()}catch(e){continue}if(v===el._mglV)continue;PCA.n++;paintCtl(el)}}\n"
         "try{window.PCA_HOOKS={stat:()=>({painted:PCA.n,seen:PCA.seen})}}catch(e){}\n"
         "/* ===== end of task PCA ===== */\n")
END = "/* ===== end of task CUL 4 ===== */\n"
if 'function pcaPaint(' not in s:
    assert s.count(END) == 1; s = s.replace(END, END + BLOCK)

# PW 4b slow branch (automation 421Thalamus does not play, while it plays)
rep("if(web){PWAU.slow++;PWAU.stale=false;PWAU.gs=false;paintAll(document);changed(false);return}",
    "if(web){PWAU.slow++;PWAU.stale=false;PWAU.gs=false;pcaPaint(document);changed(false);return}")
# MLF clip envelopes on knobs while playing
rep("if(touched&&(MLF.n++)%2===0){try{paintAll($('#fxin')||document)}catch(er){}",
    "if(touched&&(MLF.n++)%2===0){try{pcaPaint($('#fxin')||document)}catch(er){}")
# page modulators (the Vector Map version of modTick that replaces the first one)
rep("if(MOD.touched&&FRN%2===0){MOD.touched=false;paintAll($('#fxin')||document);if(typeof syncGraph==='function')sgSoon()}modPaint()};",
    "if(MOD.touched&&FRN%2===0){MOD.touched=false;pcaPaint($('#fxin')||document);if(typeof syncGraph==='function')sgSoon()}modPaint()};")
open(P, 'w', encoding='utf-8').write(s)
print('pca ok')
