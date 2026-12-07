#!/usr/bin/env python3
# for: v0.907
"""Task API-71 (UP round 17 newest part, PR3 v0.907): the clock's tick strip offset (--lfx) is written on the clock boxes
   (#tr .lcd.mdtk) and moves with the playhead; the transport bar itself no longer carries it; PR3_LFX=false brings back the old path.
   python3 tools/ui-tests/taskAPI_71.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,order:['arr','fx','tr','map']}))}"
RD = "(()=>{const E=[...document.querySelectorAll('#tr .lcd.mdtk')];return {n:E.length,v:E.map(e=>e.style.getPropertyValue('--lfx')),tr:document.getElementById('tr').style.getPropertyValue('--lfx')}})()"
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--autoplay-policy=no-user-gesture-required"])
    pg = b.new_context(viewport={'width': 1600, 'height': 950}).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    a = pg.evaluate(RD)
    ok(a['n'] >= 1, 'the clock boxes with the tick strip are there', a)
    pg.click('#bPlay'); pg.wait_for_timeout(2500)
    c = pg.evaluate(RD)
    ok(c['n'] >= 1 and all(x for x in c['v']) and len(set(c['v'])) == 1, 'every clock box carries the same --lfx while playing', c)
    pg.wait_for_timeout(1500); d = pg.evaluate(RD)
    ok(d['v'] != c['v'], 'the offset moves with the playhead', [c['v'], d['v']])
    ok(not d['tr'], 'the transport bar itself carries no --lfx', d['tr'])
    pg.evaluate("()=>{window.PR3_LFX=false}"); pg.wait_for_timeout(1500)
    e = pg.evaluate(RD)
    ok(bool(e['tr']), 'PR3_LFX=false writes it on the bar again', e['tr'])
    pg.click('#bPlay')
    ok(not logs, 'no page errors', logs)
    b.close()
print('PASS' if not FAIL else 'FAILED: %d' % len(FAIL)); sys.exit(1 if FAIL else 0)
