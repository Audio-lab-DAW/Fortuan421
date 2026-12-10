#!/usr/bin/env python3
"""task IFG (Ilja, 10 Dec 2026): never drop into the rest/CPU-saving mode while the window is in front.
Rest (PX idle frames, calm visualisers) only when the window is hidden, minimised or not focused.
Played MIDI (Push, keyboards) counts as input; sound coming out counts as busy. Idempotent.
Usage: python3 tools/edits/ifg_front_awake.py index.html"""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf8').read()

def rep(old, new, tag):
    global s
    if tag in s:
        return
    n = s.count(old)
    if n != 1:
        sys.exit(f'anchor for {tag} found {n} times')
    s = s.replace(old, new)

BLOCK = ("/* ===== task IFG (Ilja, 10 Dec 2026: 'only freeze the program when it is truly in the background'): while the window is in front\n"
 "   (visible, and focused or just used; aoFgNow) the frame scheduler never rests and the visualisers never go calm. In the background\n"
 "   (hidden, minimised, not focused) everything rests as before. Played MIDI counts as input (LINT), sound coming out as busy.\n"
 "   UI.ifg=false = the old rule (rest 3 s after the last mouse input, also in front). See tools/edits/ifg_front_awake.py. ===== */\n"
 "function ifgFront(){if(typeof UI!=='undefined'&&UI.ifg===false)return false;if(document.visibilityState!=='visible')return false;\n"
 "  try{if(typeof aoFgNow==='function')return!!aoFgNow()}catch(e){}return document.hasFocus()}\n"
 "function ifgBusy(now){return typeof UI!=='undefined'&&UI.ifg!==false&&now-PXF.loud<1000}\n")

# 1. helpers, after PXF exists
rep('function pxRest(now){if(dirty||', BLOCK + 'function pxRest(now){if(ifgFront())return false;/* task IFG */if(dirty||', 'task IFG (Ilja')
# 2. frame0: sound keeps the visualisers busy; never calm while in front
rep("const busy=play.on||LIVE.size>0||now-LINT<2500||(ctx&&ctx.currentTime-LHIT<3),calm=!busy&&now-LINT>3000,",
    "const busy=play.on||LIVE.size>0||now-LINT<2500||(ctx&&ctx.currentTime-LHIT<3)||(typeof ifgBusy==='function'&&ifgBusy(now)),calm=!busy&&now-LINT>3000&&!(typeof ifgFront==='function'&&ifgFront())/* task IFG */,",
    "ifgBusy(now)),calm")
# 3. MIDI channel messages (notes, knobs, pads; not clock or active sensing) count as input
rep("{const _cm=ctlMsg;ctlMsg=function(){PXF.wake=performance.now();",
    "{const _cm=ctlMsg;ctlMsg=function(d,data){PXF.wake=performance.now();if(data&&data[0]<0xF0&&!(typeof UI!=='undefined'&&UI.ifg===false))LINT=PXF.wake;/* task IFG */",
    "LINT=PXF.wake;/* task IFG */")
open(p, 'w', encoding='utf8').write(s)
print('ok')
