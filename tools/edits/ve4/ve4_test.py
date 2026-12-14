#!/usr/bin/env python3
# for: task VE4
"""Task VE4 check at a benchmark song (headless Chrome, about 1 minute): python3 -I tools/edits/ve4/ve4_test.py [index.html] [size] [-v]
A pretend 421Thalamus (alengine 1.42 protocol) keeps a model of every value it was given; the page's values must equal it after every step.
Passes when: the new path is on by default; after the project send one 'pmap' gives the handles; a knob drag goes as 'pv' with no 'params'
and reaches the engine within the same task (under 8 ms on the headless cloud CPU, most of it the light scene; the old path waits for round trips); a program set with no changed() goes at once;
mute and solo go as volumes; VE1's held values (value versus edit on) go through onValue; while playing and after every step the 200 ms
cross-check finds nothing (miss 0); a write round every signal is found, counted and sent; a structure change sends a new 'pmap' and the
values go on the new generation with nothing stale; an engine without 'pv' and UI.veNb=false take the old 'params' path."""
import sys, os, json
D = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(D, '..', '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
args = [a for a in sys.argv[1:] if a != '-v']
idx = args[0] if args else os.path.join(ROOT, 'index.html'); size = args[1] if len(args) > 1 else 'heavy'
src = open(idx, encoding='utf-8').read(); js = open(os.path.join(D, 've4_test.js'), encoding='utf-8').read()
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
if '-v' in sys.argv: print(json.dumps(o, indent=1)[:12000])
bad = []
def ok(name, cond):
    print(('ok   ' if cond else 'FAIL ') + name)
    if not cond: bad.append(name)
s = o['start']; n = o['on']; f = o['off']
ok('the new path is on by default', o['dfltOn'])
ok('project send, then one pmap: %d handles, live, page = engine (%d values)' % (s['handles'], s['cmp']['n']), s['proj'] >= 1 and s['pmap'] >= 1 and s['live'] and s['handles'] > 10 and s['cmp']['bad'] == 0)
ok('drag: %d pv, %d params, latency median %.2f ms max %.2f ms, page = engine' % (n['pv'], n['params'], n['med'], n['max']), n['pv'] >= 30 and n['params'] == 0 and n['med'] < 8 and n['cmp']['bad'] == 0)
ok('drag: cross-check miss %d (checks %d)' % (n['stat']['miss'], n['stat']['chk']), n['stat']['miss'] == 0 and n['stat']['chk'] >= 1)
ok('old path (UI.veNb=false): %d params, %d pv, latency median %.2f ms, page = engine' % (f['params'], f['pv'], f['med']), f['pv'] == 0 and f['params'] >= 5 and f['cmp']['bad'] == 0)
p = o['prog']
ok('program set without changed(): pv in %.2f ms, no params, page = engine, miss %d' % (p['lat'], p['stat']['miss']), p['pv'] >= 1 and p['params'] == 0 and p['lat'] < 8 and p['cmp']['bad'] == 0 and p['stat']['miss'] == 0)
ok('mute and solo go as volumes (pv %d/%d, params %d/%d)' % (o['mute']['pv'], o['solo']['pv'], o['mute']['params'], o['solo']['params']), o['mute']['pv'] >= 1 and o['solo']['pv'] >= 1 and o['mute']['params'] == 0 and o['solo']['params'] == 0 and o['mute']['cmp']['bad'] == 0 and o['solo']['cmp']['bad'] == 0)
g = o['gest']
ok('value versus edit on: held values go as pv (%d, params %d, held %d), page = engine, miss %d' % (g['pv'], g['params'], g['ve1']['held'], g['stat']['miss']), g['pv'] >= 30 and g['params'] == 0 and g['cmp']['bad'] == 0 and g['stat']['miss'] == 0)
pl = o['play']
ok('playing 4 s: miss %d (checks %d, pv %d, params %d), page = engine after stop' % (pl['stat']['miss'], pl['stat']['chk'], pl['pv'], pl['params']), pl['on'] and pl['stat']['miss'] == 0 and pl['stat']['chk'] >= 4 and pl['cmp']['bad'] == 0)
r = o['round']
ok('a write round every signal: found by the check (miss %d), sent (pv %d), page = engine' % (r['stat']['miss'], r['pv']), r['stat']['miss'] >= 1 and r['pv'] >= 1 and r['cmp']['bad'] == 0)
st = o['struct']
ok('structure change: project %d, pmap %d, gen %d -> %d, drag on the new gen (pv %d, stale %d, params %d), page = engine' % (st['proj'], st['pmap'], st['gen0'], st['gen'], st['pv'], st['stale'], st['params']), st['had'] and st['proj'] >= 1 and st['pmap'] >= 1 and st['gen'] > st['gen0'] and st['live'] and st['pv'] >= 30 and st['stale'] == 0 and st['params'] == 0 and st['cmp']['bad'] == 0)
oe = o['oldEng']
ok('engine without pv: old path (params %d, pv %d, old timer runs %d), page = engine' % (oe['params'], oe['pv'], oe['old']), not oe['active'] and oe['pv'] == 0 and oe['params'] >= 5 and oe['old'] >= 5 and oe['cmp']['bad'] == 0)
ok('no stale or unknown values at the engine (stale %d, unknown %d), no errors (%d)' % (o['totals']['stale'], o['totals']['unknown'], o['final']['err']), o['totals']['unknown'] == 0 and o['final']['err'] == 0)
ok('no page errors', not errs)
for e in errs[:5]: print('  ', e)
print('knob send run on this song: new %.2f ms avg (%d runs, max %.1f), old %.2f ms avg (%d runs)' % (n['run']['avg'], n['run']['runs'], n['run']['max'], f['run']['avg'], f['run']['runs']))
print('ve4_test: %s %d checks' % ('FAIL' if bad else 'PASS', 14 - len(bad) if not bad else len(bad)))
sys.exit(1 if bad else 0)
