#!/usr/bin/env python3
"""Task SQW: a picture that fills its device (Square lead and the other basic instruments, drums, kick...) never makes the device wider when its drawing is resized.
   The canvas's backing store (width/height attributes) used to feed back into the layout of an auto-width canvas, so the device crept wider on a high-DPI screen.
   python3 tools/ui-tests/taskSQW.py [index.html]   (AL_CHROME=/usr/bin/google-chrome)"""
# for: task SQW
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
Q = "()=>{const D=document.querySelector('#fxin .dev[data-d=inst]');return D.offsetWidth}"
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    for kopen in ('true', 'false'):
        b, pg, logs, R = boot(p, dsf=1.5); pg.set_viewport_size({'width': 2560, 'height': 1100})
        R("(()=>{const t=mkTrack('inst','square');S.tracks.push(t);selT=t.id;t.inst.kOpen=%s;changed(true);renderFx();return 1})()" % kopen); pg.wait_for_timeout(1500)
        w0 = pg.evaluate(Q)
        pg.evaluate("()=>{const c=document.querySelector('#fxin canvas.duviz');c.width=3000;c.height=300}")
        for i in range(6): pg.evaluate("()=>window.dispatchEvent(new Event('resize'))"); pg.wait_for_timeout(500)
        w1 = pg.evaluate(Q)
        ok(abs(w1 - w0) <= 1, 'Square lead (rail %s) keeps its width when the drawing is resized' % ('open' if kopen == 'true' else 'closed'), [w0, w1])
        ok(not [l for l in logs if 'pageerror' in l], 'no page errors')
        b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
