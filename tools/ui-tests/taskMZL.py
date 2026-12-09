#!/usr/bin/env python3
"""Task MZL: Map wave zoom with Follow on, paused, pointer on the LEFT side. The beat under the pointer must stay under it
   on every frame while wheeling in and out (before: the eased follow anchor glided after each step and fought the next one).
   python3 tools/ui-tests/taskMZL.py [index.html]"""
import sys, os
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
REC = r"""(()=>{window.__mz=[];const f=()=>{if(LFSG.bpp!=null&&window.__mzx!=null)__mz.push([LFSG.A+(__mzx-LFSG.ax)*LFSG.bpp,LFSG.bpp]);window.__mzr=requestAnimationFrame(f)};f();return 1})()"""
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    b, pg, logs, R = boot(p)
    R("openDemoFractals();0"); pg.wait_for_timeout(7000)
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}document.getElementById('mapw').style.height='200px'}")
    pg.wait_for_timeout(1500)
    ok(R("LFMV.on===true"), 'Map strip views on')
    R("(()=>{UI.lfWv=Object.assign({},UI.lfWv||{},{fol:true,z:1});return 1})()")
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(4000)
    R("(()=>{if(play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1500)
    ok(R("!play.on&&lfSgFol()&&lfSgOn()"), 'paused, Follow on, wave view', R("[play.on,lfSgFol(),lfSgOn()]"))
    bx = pg.evaluate("()=>{const r=document.querySelector('#lfMv [data-m=wave] canvas').getBoundingClientRect();return [r.left,r.top,r.width,r.height]}")
    for side, fx in (('left', .08), ('middle', .5), ('right', .9)):
        x = bx[0] + bx[2] * fx; y = bx[1] + bx[3] / 2
        R("(()=>{window.__mzx=(%f-document.querySelector('#lfMv [data-m=wave] canvas').getBoundingClientRect().left)/ZOOM;return 1})()" % x)
        pg.mouse.move(x, y); R(REC)
        for dy in [100] * 8 + [-100] * 8 + [60, -60] * 4:   # out, in, then back and forth fast
            pg.mouse.wheel(0, dy); pg.wait_for_timeout(25)
        pg.wait_for_timeout(600); R("(()=>{cancelAnimationFrame(__mzr);return 1})()")
        S = R("JSON.stringify(__mz)"); import json; S = json.loads(S)
        b0 = S[0][0]; dev = max(abs(q[0] - b0) / q[1] for q in S)
        zr = max(q[1] for q in S) / min(q[1] for q in S)
        ok(len(S) > 20 and zr > 3 and dev < 1.0, '%s side: the beat under the pointer stays put (max drift %.2f px, %d frames, zoom range x%.1f)' % (side, dev, len(S), zr))
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
