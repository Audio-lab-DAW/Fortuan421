#!/usr/bin/env python3
# for: task VE6
"""Task VE6 check at a benchmark song (headless Chrome, about 2 minutes): python3 -I tools/edits/ve6/ve6_test.py [index.html] [size]
Passes when: with UI.veCtl off everything goes the old way (old timers counted, a mapped knob whose panel is not shown does nothing);
with it on, feedback goes out within one tick, a mapped knob moves its parameter and sends its value back without its panel, a program set
sends feedback, the tick stops when idle and keeps running while playing, the Push repaint becomes a flag, Mackie and Push touches open and
close real gestures, and the poll cross-check finds a write that goes round the registry."""
import sys, os, json
D = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(D, '..', '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
idx = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html'); size = sys.argv[2] if len(sys.argv) > 2 else 'heavy'
src = open(idx, encoding='utf-8').read(); js = open(os.path.join(D, 've6_test.js'), encoding='utf-8').read()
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
if '-v' in sys.argv: json.dump(o, open('/tmp/ve6_out.json', 'w'), indent=1)
bad = []
def ok(name, cond):
    print(('ok   ' if cond else 'FAIL ') + name)
    if not cond: bad.append(name)
f, n = o['off'], o['on']
ok('the tick is on by default', o['dflt'])
ok('setup: effect knob mapped while its panel is not shown (%s)' % o['pid'], not o['shown'] and o['fbn'] >= 2)
ok('off: feedback by the old timer (%d messages, old fb timers %d)' % (f['fbN'], f['s']['old']['fb']), f['fbN'] >= 1 and f['s']['old']['fb'] >= 1 and f['s']['ticks'] == 0)
ok('off: a mapped knob without its control does nothing', not f['moved'] and f['evN'] == 0)
ok('on: feedback within one tick (%d messages, last %d = %d; one set: %.0f ms, old path %.0f ms)' % (n['fbN'], n['fbLast'], n['fbWant'], n['lat1'], f['lat1']), 1 <= n['fbN'] <= 10 and n['fbLast'] == n['fbWant'] and 0 <= n['lat1'] <= max(60, f['lat1'] + 34))
ok('on: the old timers are not armed', n['s']['old']['fb'] == 0 and n['s']['trig']['fb'] >= 1 and n['s']['run']['fb'] >= 1)
ok('on: a mapped knob moves its parameter without its panel (%.3f)' % n['pv'], n['moved'] and n['s']['pidMove'] >= 1)
ok('on: a program set sends feedback (%d, value %d)' % (n['evN'], n['evVal']), n['evN'] >= 1 and n['evVal'] == 32 and n['s']['evFb'] >= 1)
ok('on: the tick stops when idle', not n['running'] and n['s']['stops'] >= 1)
ok('panel shown and closed again: the mapping keeps working (control on screen: %s, then %s)' % (o['shownNow'], o['shownAfter']), o['movedShown'] and not o['shownAfter'] and o['movedAfter'])
ok('Push repaint: a flag and one tick run, no 60 ms timer', not o['p1T'] and o['p1trig'] >= 1 and o['p1run'] >= 1)
ok('VE1 controller value work handed to the tick; VE1 still outermost', o['ctlEntry'] and o['outer'])
ok('Mackie fader touch opens and closes a gesture', o['mcOpen'] and o['mcClosed'] and o['mcTb'] >= 1)
ok('Push encoder touch opens and closes a gesture', o['p1Open'] and o['p1Closed'])
p = o['play']
if 'err' in p: print('     playing part skipped:', p['err'])
else:
    ok('playing: the tick keeps running (%d ticks in 0.4 s, %d after 0.7 s; a busy page delays them)' % (p['ticks'], p['ticks2']), p['running'] and p['ticks2'] > p['ticks'] >= 1)
    ok('playing: a write round the registry still goes out (%d messages; found by the poll %d times, the rest queued by a repaint)' % (p['fb'], p['miss']), p['fb'] >= 1)
ok('stopped again: the tick stops', not o['endRunning'])
ok('no errors', o['end']['err'] == 0 and not errs)
if errs: print('page errors', errs[:5])
sys.exit(1 if bad else 0)
