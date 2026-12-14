#!/usr/bin/env python3
# for: task VE8
"""Task VE8 check (headless Chrome, about 1 minute): python3 -I tools/edits/ve8/ve8_test.py [index.html] [size] [-v]
The page side of 421Thalamus' value report (alengine 1.46): a pretend engine answers, meter lines with "pv" go through nbMIn."""
import sys, os, json
D = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(D, '..', '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
args = [a for a in sys.argv[1:] if a != '-v']
idx = args[0] if args else os.path.join(ROOT, 'index.html'); size = args[1] if len(args) > 1 else 'heavy'
src = open(idx, encoding='utf-8').read(); js = open(os.path.join(D, 've8_test.js'), encoding='utf-8').read()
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
if '-v' in sys.argv: print(json.dumps(o, indent=1)[:8000])
bad = []
def ok(name, cond):
    print(('ok   ' if cond else 'FAIL ') + name)
    if not cond: bad.append(name)
s, v, b, r, f, od = o['start'], o['vals'], o['bad'], o['remap'], o['off'], o['old']
ok('on by default; after the handle table the page asks for the report with all (%s)' % s['sub'], o['dflt'] and s['live'] and s['on'] and s['sub'] and s['sub'][-1] == {'on': True, 'all': True})
ok('%d reported values reach VE_HOOKS.rep by parameter id (bad %d); the report part of a line %.3f ms (whole first line %.3f ms)' % (v['n'], v['bad'], v['rep'], v['ms']), v['n'] >= 50 and v['bad'] == 0 and v['rep'] < 0.5)
ok('subscribers get every value with the frame (%d calls, last %s), frame() %s' % (len(v['subs']), v['subs'][-1] if v['subs'] else None, v['frame']), v['subs'][-1] == [v['n'], 48000] and v['frame'] == 48000)
ok('a stale generation is counted and not shown (stale %d), an unknown handle counted (unknown %d)' % (b['stat']['stale'], b['stat']['unknown']), b['stat']['stale'] == 1 and b['stat']['unknown'] == 1 and abs(b['v0'] - 1) < 1e-9 and b['subs'] == [[1, 2]])
ok('a new table asks again with all and clears the old values (%s, %d left)' % (r['sub'], r['cleared']), r['sub'] == [{'on': True, 'all': True}] and r['cleared'] == 0)
ok('UI.vePvr=false turns the engine report off (%s)' % f['sub'], f['sub'] == [{'on': False, 'all': False}] and not f['on'])
ok('an engine without "pvr" is never asked (%s)' % od['sub'], od['sub'] == [] and not od['can'])
ok('no errors in the report path (%d)' % o['final']['page']['err'], o['final']['page']['err'] == 0)
ok('no page errors', not errs)
for e in errs[:5]: print('  ', e)
print('ve8_test: %s' % ('FAIL' if bad else 'PASS'))
sys.exit(1 if bad else 0)
