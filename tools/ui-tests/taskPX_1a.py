#!/usr/bin/env python3
"""Task PX 1a: the idle frame. At rest (not playing, silent, nothing to redraw, no input for 3 s) most frames skip the frame
   function; input, a script call, a redraw request, a controller message or Play bring the full rate back at once; four full
   frames still run every 400 ms; the logo's animation and the frame counter keep going; UI.pxIdle=false = as before.
   python3 tools/ui-tests/taskPX_1a.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PX
ST = "()=>{const s=PX_HOOKS.stat();return [s.idle,s.full,s.skipped]}"          # read on window: does not wake the app
def span(pg, ms):
    a = pg.evaluate(ST); pg.wait_for_timeout(ms); b = pg.evaluate(ST); return b[0], b[1] - a[1], b[2] - a[2]
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof PXF==='object'&&typeof pxRest==='function'&&typeof PX_HOOKS.wake==='function'&&Array.isArray(PX_HOOKS.busy)"), 'the scheduler state and its hooks are there')
    ok(pg.evaluate("()=>typeof window.PX_HOOKS.stat==='function'"), 'window.PX_HOOKS.stat reads without waking')
    # (task API-72) a slow runner spends one frame of ~4 s building the song's clip pictures after load: let it settle (first rest) before measuring
    for _ in range(60):
        if pg.evaluate(ST)[0]: break
        pg.wait_for_timeout(500)
    STILL = R("(()=>{UI.glassChecked=1;return !!aoStill()})()"); pg.wait_for_timeout(300); idle, full, skip = span(pg, 1200)
    ok(not idle and skip == 0 and full > 3, 'just after a script call: every frame in full', (idle, full, skip))
    # a fresh install measures the glass for 4 s after start (it asks for a redraw every frame): wait until that is over
    for _ in range(40):
        pg.wait_for_timeout(400)
        if pg.evaluate(ST)[0]: break
    idle, full, skip = span(pg, 2400)
    ok(idle and skip > full, 'after 3 s of rest: most frames are idle frames', (idle, full, skip))
    ok(4 <= full <= 6 * 4 + 8, 'full frames still come in beats (about four every 400 ms)', (full, skip))
    a = pg.evaluate("()=>{const c=document.getElementById('atomC');return c?c.toDataURL():''}")
    pg.wait_for_timeout(700); a2 = pg.evaluate("()=>{const c=document.getElementById('atomC');return c?c.toDataURL():''}")
    ok(STILL or not a or a != a2, 'the logo keeps moving at rest', (STILL, len(a)))
    idle = pg.evaluate(ST)[0]; ok(idle, 'still at rest after reading (window reads do not wake)')
    # a redraw request: full frames at once, then rest again without waiting 3 s
    n0 = pg.evaluate(ST); R("(()=>{PXF.wake=0;dirty=true;return 1})()"); pg.wait_for_timeout(250); n1 = pg.evaluate(ST)
    ok(n1[1] - n0[1] >= 2 and not R("(()=>{const d=dirty;PXF.wake=0;return d})()"), 'dirty: drawn at once (a burst of full frames)', (n0, n1))
    # input wakes: a pointer move, then 1 s later still awake
    pg.wait_for_timeout(600); pg.mouse.move(400, 300); pg.mouse.move(420, 310); idle, full, skip = span(pg, 900)
    ok(skip == 0 and full > 3, 'a pointer move: full rate at once and for the next seconds', (idle, full, skip))
    pg.wait_for_timeout(3400); ok(span(pg, 800)[2] > 0, 'and at rest again 3 s after the last input')
    # a controller message wakes
    ok(R("(()=>{PXF.wake=0;try{ctlMsg({name:'px-test',prof:null},new Uint8Array([0xB0,7,64]))}catch(e){}return PXF.wake})()") > 0, 'a controller message wakes it')
    # a busy hook from another lane keeps the full rate
    R("(()=>{window.__pxb=1;PX_HOOKS.busy.push(()=>window.__pxb);PXF.wake=0;return 1})()"); pg.wait_for_timeout(300)
    R("(()=>{PXF.wake=0;return 1})()"); idle, full, skip = span(pg, 900); ok(skip == 0, 'PX_HOOKS.busy keeps every frame full', (idle, full, skip))
    pg.evaluate("()=>{window.__pxb=0}"); R("(()=>{PXF.wake=0;return 1})()"); pg.wait_for_timeout(500); ok(span(pg, 900)[2] > 0, 'and rest returns when the hook says so')
    # the switch
    R("(()=>{UI.pxIdle=false;PXF.wake=0;return 1})()"); pg.wait_for_timeout(300); R("(()=>{PXF.wake=0;return 1})()"); idle, full, skip = span(pg, 900)
    ok(skip == 0, 'UI.pxIdle=false: every frame in full, as before', (idle, full, skip))
    R("(()=>{delete UI.pxIdle;PXF.wake=0;return 1})()")
    pg.wait_for_timeout(300)
    R("(()=>{PXF.wake=0;window.__f1=[FRN,PXF.skip];setTimeout(()=>{window.__f2=[FRN,PXF.skip]},1500);return 1})()"); pg.wait_for_timeout(1700)
    f1, f2 = pg.evaluate("()=>[window.__f1,window.__f2]")
    ok(f2[1] > f1[1] + 3 and f2[0] - f1[0] >= 4 * (f2[1] - f1[1]), 'the frame counter keeps counting at rest (the mixer\'s every-2nd-frame parts keep their turn)', (f1, f2))
    # playing: never idle
    R("(()=>{try{ensureCtx()}catch(e){}start();return 1})()"); pg.wait_for_timeout(400); R("(()=>{PXF.wake=0;return 1})()"); idle, full, skip = span(pg, 1000)
    ok(R("play.on") and skip == 0 and full >= 1, 'playing: every frame in full', (idle, full, skip))
    R("(()=>{stop();return 1})()"); pg.wait_for_timeout(300)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
