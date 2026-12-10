#!/usr/bin/env python3
"""task P1W6 (Ilja, 10 Dec 2026): Scales off gets the top-to-bottom row sweep too; Repeat on/off cues fire from the arpeggiator's
state (PRP.on). The cue clock starts at the first timer tick, so a busy moment in the app right after the press
(opening the devices panel or the browser) delays a cue instead of eating it.
Run: python3 tools/edits/p1w6_off_cues_clock.py index.html"""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'task P1W6' in s:
    print('already applied'); sys.exit(0)
def rep(old, new):
    global s
    assert s.count(old) == 1, (s.count(old), old[:70])
    s = s.replace(old, new)
rep("if(fx.k==='accoff'||fx.k==='repoff'){", "if(fx.k==='accoff'||fx.k==='repoff'||fx.k==='scoff'){")
rep("k==='accoff'||k==='repoff'?220:250}", "k==='accoff'||k==='repoff'||k==='scoff'?220:250}")
rep("P1W.fx={k,t0:performance.now(),", "P1W.fx={k,t0:0,v:0,")
rep("p1wTick();if(!P1W.iv)P1W.iv=setInterval(p1wTick,P1W.T)}",
    "if(!P1W.iv)P1W.iv=setInterval(p1wTick,P1W.T)}/* task P1W6: the first frame comes from the timer, when the app is free again */")
rep("const ms=performance.now()-(fx?fx.t0:0),done=!fx||ms>=fx.ms;",
    "const now=performance.now();if(fx){if(!fx.t0)fx.t0=now;fx.v=now-fx.t0}/* task P1W6: the clock starts at the first timer frame */\n  const ms=fx?fx.v:0,done=!fx||ms>=fx.ms;")
rep("if(!!st.scales&&!s0)p1wStart(d,'sc');", "if(!!st.scales&&!s0)p1wStart(d,'sc');else if(!st.scales&&s0)p1wStart(d,'scoff');")
rep("pf.msg=function(d,a){const r=_m.apply(this,arguments);try{if(d&&d.p1&&!ML.on&&(a[0]&0xF0)===0xB0&&(a[1]===110||a[1]===111)&&a[2]>0&&!(PBR.fl&&PBR.fl.has(d)))p1wStart(d,'rip')}",
    "pf.msg=function(d,a){const rp=!!(PRP.on&&PRP.d===d),r=_m.apply(this,arguments);try{const rq=!!(PRP.on&&PRP.d===d);if(d&&d.p1&&rq!==rp)p1wStart(d,rq?'rep':'repoff');/* task P1W6: Repeat on/off */\n    else if(d&&d.p1&&!ML.on&&(a[0]&0xF0)===0xB0&&(a[1]===110||a[1]===111)&&a[2]>0&&!(PBR.fl&&PBR.fl.has(d)))p1wStart(d,'rip')}")
open(p, 'w', encoding='utf-8').write(s)
print('ok')
