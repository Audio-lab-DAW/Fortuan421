#!/usr/bin/env python3
# for: task VE5
"""Task VE5 check at the Heavy benchmark song (headless Chrome, about 2 minutes): python3 -I tools/edits/ve5/ve5_test.py [index.html] [size]
Passes when: a click elsewhere followed by a value moved round the registry turns automation off with UI.veEvt off (the old false "off") and not
with it on; a real drag turns it off at once; Write records from events with the cross-check at zero; Touch releases at pointer up (old: 400 ms
after the last move) and at a touch-sensor release, stays held while the sensor is touched; macro learn links from a drag; off = no subscribers."""
import sys, os, json
D = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(D, '..', '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
idx = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html'); size = sys.argv[2] if len(sys.argv) > 2 else 'heavy'
src = open(idx, encoding='utf-8').read(); js = open(os.path.join(D, 've5_test.js'), encoding='utf-8').read()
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
print(json.dumps(o)[:6000]) if '-v' in sys.argv else None
bad = []
def ok(name, cond):
    print(('ok   ' if cond else 'FAIL ') + name)
    if not cond: bad.append(name)
ok('registered fader', o['hasRec'])
ok('switch off: click elsewhere + outside write = the old false "automation off"', o['false_off']['off'])
ok('switch on: no false "automation off" (ovrSkip %d)' % o['false_on']['st']['ovrSkip'], not o['false_on']['off'] and o['false_on']['st']['ovrSkip'] >= 1)
ok('real drag: automation off at once, from the event', o['drag_ovr']['offMid'] and o['drag_ovr']['st']['ovr'] >= 1)
w = o['write']
ok('Write: points from events (%d), loop found nothing, no miss' % w['pts'], w['pts'] >= 3 and w['rec'] >= 3 and w['sRec'] == 0 and w['miss'] == 0 and w['err'] == 0)
a, c = o['touch_off'], o['touch_on']
ok('Touch held during the drag (old and new)', a['inMid'] and c['inMid'] and c['heldStill'])
ok('Touch releases at pointer up: new %d ms, old %d ms' % (c['relMs'], a['relMs']), 0 <= c['relMs'] <= 15 and c['st']['rel'] >= 1)
s = o['sensor']
ok('touch sensor: held while touched, released at release', s['heldStill'] and s['relNow'])
ok('macro learn from a drag', o['learn']['routes'] == [o['pid']] and o['learn']['st']['learn'] >= 1)
ok('switch off: no subscribers', o['offSubs'] == 0)
ok('no page errors', not errs)
if errs: print('page errors', errs[:5])
sys.exit(1 if bad else 0)
