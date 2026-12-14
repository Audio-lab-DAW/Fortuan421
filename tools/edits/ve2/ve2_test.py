#!/usr/bin/env python3
# for: task VE2
"""Task VE2 check at the Heavy benchmark song (headless Chrome, a few minutes): python3 -I tools/edits/ve2/ve2_test.py [index.html] [size]
Passes when: with the pass on (the default), playing automation on up to 400 parameters makes no page search for controls per frame (old: one per
painter call), the painters cost no more than the old ones, no control is left showing a stale value, the index cross-check stays clean,
a render just before a paint is seen, ctlPaintId repaints, data-c changes and removals are followed, and switching off restores the old path."""
import sys, os, json
D = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(D, '..', '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
idx = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html'); size = sys.argv[2] if len(sys.argv) > 2 else 'heavy'
src = open(idx, encoding='utf-8').read(); js = open(os.path.join(D, 've2_test.js'), encoding='utf-8').read()
js = js[js.index('async()=>'):]
with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path=os.environ.get('AL_CHROME', '/usr/bin/google-chrome'), args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], headless=True)
    pg = b.new_context(viewport={'width': 1920, 'height': 1080}).new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.on('console', lambda m: errs.append(m.text[:300]) if m.type == 'error' and 'VE2' in m.text else None)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(4000)
    run = lambda f, a=None: pg.evaluate('([f,a])=>AudioLab.run("("+f+")")(a)', [f, a])
    run('(s)=>BMK_HOOKS.open(s).then(t=>{window.__T=t})', size); pg.wait_for_function('()=>window.__T', timeout=90000); pg.wait_for_timeout(4000)
    o = run(js); b.close()
if os.environ.get('VE2_STK'):
    for k in ('off','on'):
        print(k); [print('  ',n,w) for w,n in o[k]['stk']]
bad = []
def ok(name, cond):
    print(('ok   ' if cond else 'FAIL ') + name)
    if not cond: bad.append(name)
print('lanes %d, controls in the page %d' % (o['lanes'], o['ctls']))
for k in ('off', 'on'):
    r = o[k]; print('%-5s searches/frame %.2f (whole page %.3f, cross-check %.3f)  painter ms/frame %.3f  calls %d  fps %.1f  stale %d %s' % (k, r['qsaPerFrame'], r['pageSearchPerFrame'], r['xPerFrame'], r['paintMsPerFrame'], r['calls'], r['fps'], r['stale']['n'], r['stale']['ids']))
ok('old path searched the page while playing (baseline)', o['off']['qsaPerFrame'] > 0)
for k in ('on',):
    r = o[k]; v = r['ve2']
    ok(k + ': no whole-page search for controls per frame (besides the once-a-second cross-check)', r['pageSearchPerFrame'] < 0.02)
    ok(k + ': painter cost at or below the old one', r['paintMsPerFrame'] <= o['off']['paintMsPerFrame'] * 1.1 + 0.02)
    ok(k + ': no stale control, index cross-check clean, no errors', r['stale']['n'] == 0 and v['xbad'] == 0 and v['err'] == 0)
    ok(k + ': painted something', v['painted'] > 0 and v['pass'] > 0)
ok('render just before a paint is seen', o['renderThenPaint'])
ok('ctlPaintId repaints from the index without a search', o['ctlPaintId']['ok'] and o['ctlPaintId']['qsa'] == 0)
ok('data-c change and removal followed', o['follow']['attr'] and o['follow']['removed'])
ok('on by default; UI.vePaint=false disconnects the index', o['offAgain'] and o['onDefault'])
print('one whole-page pass, nothing changed: old %.3f ms, index %.3f ms' % (o['passMsOld'], o['passMsNew']))
if errs: print('page errors', errs[:5])
ok('no page errors', not errs)
sys.exit(1 if bad else 0)
