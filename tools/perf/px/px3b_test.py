#!/usr/bin/env python3
"""Task PX 3b: the Play button's beat glow: the filter part is one Web Animation per beat (pxGlowF), not a filter written
   each frame: while playing the inline filter stays empty, about one animation start per beat (no restarts), the shown
   brightness follows the old curve 1 + .55 * acc * exp(-dt / 45 ms), Stop ends it, UI.pxGlow=false = as before.
   python3 tools/perf/px/px3b_test.py [index.html] [out dir]   (move to tools/ui-tests/taskPX_3b.py when 3b is applied)"""
import sys, os, json, math
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ui-tests', 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'test-songs'))
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PX
SAMPLE = ("new Promise(res=>{const out=[];const b=document.getElementById('bPlay');const t0=performance.now();const s0=PXGL.starts;"
          "const f=()=>{const bd=curDisp(),spb=60/S.bpm,dt=(((bd%1)+1)%1)*spb,acc=Math.floor(bd)%4===0?1:.7;"
          "const m=/brightness\\(([\\d.]+)\\)/.exec(getComputedStyle(b).filter);out.push([dt,acc,m?+m[1]:1,b.style.filter?1:0,Math.floor(bd)]);"
          "if(performance.now()-t0<3000)requestAnimationFrame(f);else res({out,starts:PXGL.starts-s0})};requestAnimationFrame(f)})")
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pxGlowF==='function'&&typeof PXGL==='object'"), 'pxGlowF is there')
    R("(()=>{UI.flashSrc='beat';try{ensureCtx()}catch(e){}start();return 1})()")
    pg.wait_for_timeout(1500)
    r = pg.evaluate('c=>AudioLab.run(c)', SAMPLE)
    o = r['out']; beats = len(set(x[4] for x in o))
    ok(sum(x[3] for x in o) == 0, 'no inline filter written while playing', sum(x[3] for x in o))
    ok(beats - 1 <= r['starts'] <= beats + 1, 'one animation a beat', (r['starts'], beats))
    err = sorted(abs(x[2] - (1 + .55 * x[1] * math.exp(-x[0] / .045))) for x in o)
    ok(err[len(err) // 2] < .03, 'brightness follows the old curve (median)', err[len(err) // 2])
    ok(max(x[2] for x in o) > 1.1, 'the pulse is seen', max(x[2] for x in o))
    R("(()=>{stop();return 1})()"); pg.wait_for_timeout(500)
    ok(R("(()=>{const b=document.getElementById('bPlay');return b.getAnimations().filter(a=>!(a instanceof CSSTransition)).length===0&&!b.style.filter&&getComputedStyle(b).filter==='none'})()"), 'Stop ends it')
    R("(()=>{UI.pxGlow=false;start();return 1})()"); pg.wait_for_timeout(1500)
    r = pg.evaluate('c=>AudioLab.run(c)', SAMPLE)
    ok(sum(x[3] for x in r['out']) > 0 and r['starts'] == 0, 'UI.pxGlow=false: the inline filter as before', r['starts'])
    R("(()=>{stop();UI.pxGlow=undefined;return 1})()")
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
