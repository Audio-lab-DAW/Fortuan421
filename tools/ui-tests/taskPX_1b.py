#!/usr/bin/env python3
"""Task PX 1b: the Map strip's analysers (lfMvTick) and the device strip's width field (s1Loop) rest with the frame function.
   One rest decision a frame (pxDecide, cached by the frame's time stamp); at rest both loops skip the idle frames and keep going;
   playing or touched: never skipped; smStill gives the same answer as before.
   python3 tools/ui-tests/taskPX_1b.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PX
ST = "()=>{const s=PX_HOOKS.stat();return [s.idle,s.full,s.skipped]}"
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pxDecide==='function'&&typeof PXF.gs==='number'"), 'pxDecide and the loop counter are there')
    ok(R("(()=>{const t=performance.now()+1e6,a=pxDecide(t),l=PXF.left,h=PXF.hb,c=pxDecide(t);return a===c&&PXF.left===l&&PXF.hb===h})()"), 'one decision a frame: a second ask in the same frame changes nothing')
    ok(R("(()=>{let m=false;try{m=matchMedia('(prefers-reduced-motion: reduce)').matches}catch(e){}return smStill()===(m||!!aoStill())})()"), 'smStill: the same answer as before')
    R("(()=>{UI.glassChecked=1;return 1})()")
    for _ in range(40):
        pg.wait_for_timeout(400)
        if pg.evaluate(ST)[0]: break
    S2 = "()=>{const s=PX_HOOKS.stat();return [s.idle,s.full,s.skipped,s.loops]}"
    s1 = pg.evaluate(S2); pg.wait_for_timeout(2400); s2 = pg.evaluate(S2)
    skips = s2[2] - s1[2]; gl = s2[3] - s1[3]
    ok(s2[0] and skips > 0, 'at rest', (s1, s2))
    ok(gl >= skips, 'at rest both loops skip the idle frames (loop skips >= idle frames)', (gl, skips))
    ok(gl <= 2 * skips + 4, 'and only the idle frames (two loops)', (gl, skips))
    ok(R("typeof lfMvTick==='function'&&s1Loop.name==='s1Loop'"), 'the loops are there and keep their names (the recorder names them)')
    pg.wait_for_timeout(1200); pg.mouse.move(400, 300); pg.mouse.move(420, 310); pg.wait_for_timeout(100)
    g3 = pg.evaluate(S2)[3]; pg.wait_for_timeout(900); g4 = pg.evaluate(S2)[3]
    ok(g4 == g3, 'after input: the loops run every frame', (g3, g4))
    R("(()=>{try{ensureCtx()}catch(e){}start();return 1})()"); pg.wait_for_timeout(400); R("(()=>{PXF.wake=0;return 1})()"); g5 = pg.evaluate(S2)[3]; pg.wait_for_timeout(1000); g6 = pg.evaluate(S2)[3]
    ok(R("play.on") and g6 == g5, 'playing: never skipped', (g5, g6))
    R("(()=>{stop();return 1})()"); pg.wait_for_timeout(300)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
