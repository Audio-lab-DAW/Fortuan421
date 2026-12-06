#!/usr/bin/env python3
# draft check for tools/perf/pa/pa9.py (NOT APPLIED; not a gate test)
"""Task PA 9: Center follow moves the canvas's sub-step offset by a Web Animation. Pins: while Center follow plays, one
   animation moves arr and its shown offset stays within a device pixel of SUBPX (what frame0 computes); it is kept across
   frames, not restarted every frame; the view still follows and the playhead moves; the playhead layer still compensates
   (SUBAP = SUBPX); Edge follow, UI.paGlide=false and Stop have no animation and write the inline transform as before;
   an edit while playing redraws; idle, nothing is redrawn on its own.
   python3 tools/ui-tests/taskPA_9.py [index.html] [out dir]"""

import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "ui-tests", "taskFT_F14a.py"), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
POS = ("(()=>{const d=(window.devicePixelRatio||1)*ZOOM,an=arr.getAnimations().filter(a=>!(a instanceof CSSTransition));"
       "const m=new DOMMatrix(getComputedStyle(arr).transform==='none'?'':getComputedStyle(arr).transform);"
       "return {anims:an.length,diff:Math.abs(-m.m41-SUBPX)*d,sub:SUBPX,ap:SUBAP,starts:PAGL.starts,keep:PAGL.keep,inl:arr.style.transform,x:V.x,b:curDisp()}})()")
COUNT = "(()=>{const C=window.PAC={full:0,ph:0};const d=drawArr;drawArr=function(ph){if(ph)C.ph++;else C.full++;return d.apply(this,arguments)}})()"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    ok(R("typeof paSubGlide==='function'&&typeof PAGL==='object'"), 'the change is in the page (paSubGlide, PAGL)')
    R(COUNT); R("ensureCtx();ctx.resume();const f=arrW/(400*4)/V.ppb;zoomAround(f,1,0,0);clampV();dirty=true")
    pg.wait_for_timeout(600)
    R("stop();setFollow(true,'center');pos=200;start()"); pg.wait_for_timeout(1500)
    xs = []
    for i in range(6):
        xs.append(J(POS)); pg.wait_for_timeout(250)
    ok(all(x['anims'] == 1 for x in xs), 'Center follow playing: one animation moves the canvas', xs[:2])
    ok(all(x['diff'] <= 1.0 for x in xs), 'its shown offset is within a device pixel of SUBPX', [round(x['diff'], 3) for x in xs])
    ok(all(x['ap'] == x['sub'] for x in xs), 'the playhead layer still compensates (SUBAP = SUBPX)', xs[:2])
    ok(xs[-1]["keep"] > xs[0]["keep"] and xs[-1]["keep"] > xs[-1]["starts"] - xs[0]["starts"], "the animation is kept across frames, not restarted every frame", (xs[0], xs[-1]))
    ok(xs[-1]['x'] > xs[0]['x'] and xs[-1]['b'] > xs[0]['b'], 'the view follows and the playhead moves', (xs[0], xs[-1]))
    R("UI.paGlide=false"); pg.wait_for_timeout(400); x = J(POS)
    ok(x['anims'] == 0 and x['diff'] <= 0.01, 'UI.paGlide=false: no animation, the inline transform as before', x)
    R("UI.paGlide=undefined;setFollow(true,'edge');pos=96;V.x=Math.max(0,96-arrW/V.ppb*.85);clampV();dirty=true"); pg.wait_for_timeout(1500); x = J(POS)
    ok(x['anims'] == 0 and x['diff'] <= 0.01, 'Edge follow: no animation, as before', x)
    SUM = "(()=>{const g=arr.getContext('2d'),r=g.getImageData(0,0,arr.width,arr.height).data;let s=0;for(let i=0;i<r.length;i+=64)s+=r[i]+r[i+1]*3+r[i+2]*7;return s})()"
    R("setFollow(true,'center');window.PAE={t:S.tracks[0],c0:S.tracks[0].color}"); pg.wait_for_timeout(500)
    a = J(SUM); R("PAE.t.color='#ff00ff';dirty=true"); pg.wait_for_timeout(300); a2 = J(SUM); R("PAE.t.color=PAE.c0;dirty=true")
    ok(a > 0 and a != a2, 'an edit while playing redraws the arrangement (a track colour)', [a, a2])
    R("stop()"); pg.wait_for_timeout(800); x = J(POS)
    ok(x['anims'] == 0 and x['inl'] == '', 'Stop: no animation, no offset', x)
    i0 = J("{f:PAC.full,p:PAC.ph}"); pg.wait_for_timeout(1500); i1 = J("{f:PAC.full,p:PAC.ph}")
    ok(i1['f'] - i0['f'] <= 8 and i1['p'] - i0['p'] <= 8, 'idle: the arrangement is not redrawn on its own', [i0, i1])
    errs = [x for x in logs if 'AudioContext' not in x and '404' not in x]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
