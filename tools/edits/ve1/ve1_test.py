#!/usr/bin/env python3
# for: task VE1
"""Task VE1 check at the Heavy benchmark song (headless Chrome, about 3 minutes): python3 -I tools/edits/ve1/ve1_test.py [index.html] [size]
Passes when: with UI.veGest off a 40-step drag runs the edit chain 40 times (as before); with it on the chain runs 0 times during the
drag and once at the end, with one undo step; the same for a wheel run, a controller message run and a pointer-up that never arrives;
a double-click is one edit at once; a program set is an event without a gesture; the cross-check finds a direct write and nothing else."""
import sys, os, json
D = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(D, '..', '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
idx = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html'); size = sys.argv[2] if len(sys.argv) > 2 else 'heavy'
src = open(idx, encoding='utf-8').read(); js = open(os.path.join(D, 've1_test.js'), encoding='utf-8').read()
js = js[js.index('async()=>'):]
with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path=os.environ.get('AL_CHROME', '/usr/bin/google-chrome'), args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], headless=True)
    pg = b.new_context(viewport={'width': 1920, 'height': 1080}).new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(4000)
    run = lambda f, a=None: pg.evaluate('([f,a])=>AudioLab.run("("+f+")")(a)', [f, a])
    run('(s)=>BMK_HOOKS.open(s).then(t=>{window.__T=t})', size); pg.wait_for_function('()=>window.__T', timeout=90000); pg.wait_for_timeout(4000)
    o = run(js); b.close()
bad = []
def ok(name, cond):
    print(('ok   ' if cond else 'FAIL ') + name)
    if not cond: bad.append(name)
for k in ('knob', 'hdr'):
    a, c = o[k + '_off'], o[k + '_on']
    ok(k + ' off: the chain runs every step (%d)' % a['mid']['chain'], a['mid']['chain'] >= 38 and a['ve']['held'] == 0)
    ok(k + ' on: no chain run during the drag, one at the end', c['mid']['chain'] == 0 and c['endChain'] == 1 and c['ve']['flush'] == 1)
    ok(k + ' on: one undo step, one gesture, graph still synced (%d)' % c['mid']['sg'], c['undo'] == 1 and c['ve']['tb'] == 1 and c['ve']['te'] == 1 and c['mid']['sg'] >= a['mid']['sg'] - 2)
    print('     frames per second during the drag: off %.1f, on %.1f' % (a['fps'], c['fps']))
ok('wheel: held, then one edit', o['wheel_mid'] == 0 and o['wheel']['chain'] == 1 and o['wheel']['held'] == 10)
ok('double-click: one edit at once', o['dbl']['chain'] == 1)
ok('program set: an event, no gesture', o['prog']['by'].get('prog') == 1 and o['prog']['tb'] == 0)
ok('veSet program source: a value, no edit', o['api_prog']['chain'] == 0)
ok('veTouch + veSet: one edit at release', o['api_touch_mid'] == 0 and o['api_touch']['chain'] == 1)
ok('controller messages: held, one edit after 300 ms', o['midi_mid'] == 0 and o['midi']['chain'] == 1 and o['midi']['held'] == 12)
ok('lost pointer-up: ended by the watchdog', o['lost']['late'] == 1 and o['lost']['chain'] == 1 and o['lost']['open'] == 0)
ok('cross-check quiet, then finds a direct write', o['cross']['miss'] == 0 and o['cross2']['miss'] >= 1)
ok('outermost changed wrapper, no errors', o['cross']['outer'] and o['cross']['err'] == 0 and not errs)
print('overhead: paEnum %.2f ms (registry off %.2f), pmScan %.3f ms (no cross-check %.3f), one set %d ns (bare %d ns)' % (o['paEnumMs'], o['paEnumMsOff'], o['pmScanMs'], o['pmScanMsNoX'], o['setNs'], o['setNs0']))
if errs: print('page errors', errs[:5])
sys.exit(1 if bad else 0)
