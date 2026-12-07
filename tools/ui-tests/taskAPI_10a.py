#!/usr/bin/env python3
# for: v0.904 (task API-10a; API 7 Dec: no index.html commit names API-10a, so the gate skipped this test)
"""Task API-10a (speed row 10, the user's yes 7 Dec 01:53): the Map strip's views (lfMvFrame) draw at most about 60 times a second:
fed screen frames at 240 Hz they draw ~60 a second (was 120); at 60 Hz they keep 30 (never more often than before); a change
(LFMV.t=0) still draws at the next frame. python3 tools/ui-tests/taskAPI_10a.py [index.html]"""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
JS = r"""(hz)=>{const A=window.API10;if(!A)return{nohook:1};if(!A.on())return{off:1};const raf=window.requestAnimationFrame;window.requestAnimationFrame=()=>0;
let t=performance.now()+1000,n=0,first=-1;try{A.kick();A.tick(t);t+=1000/hz;const n0=A.n;for(let i=1;i<=hz;i++){A.tick(t);t+=1000/hz}n=A.n-n0;
 const n1=A.n;A.kick();A.tick(t);first=A.n-n1}finally{window.requestAnimationFrame=raf}
return{n,first}}"""
with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 900}); pg = ctx.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version&&window.API10", timeout=120000); pg.wait_for_timeout(3000)
    pg.keyboard.press('Escape'); pg.wait_for_timeout(500)
    r240 = pg.evaluate(JS, 240); r60 = pg.evaluate(JS, 60); r144 = pg.evaluate(JS, 144)
    if r240.get('off') or r240.get('nohook'): ok(False, 'Map strip views running (LFMV.on)', r240)
    else:
        ok(50 <= r240['n'] <= 64, '240 Hz: the Map views draw about 60 times a second', r240)
        ok(29 <= r60['n'] <= 31, '60 Hz: still 30 a second (not more than before)', r60)
        ok(r144['n'] <= 73, '144 Hz: no more than before (72)', r144)
        ok(r240['first'] == 1, 'a change draws at the next frame', r240)
    ok(not errs, 'no page errors', errs)
    b.close()
print('PASS' if not FAIL else 'FAIL: ' + ', '.join(FAIL)); sys.exit(1 if FAIL else 0)
