#!/usr/bin/env python3
# for: v0.904 (task API-29a; API 7 Dec: no index.html commit names API-29a, so the gate skipped this test)
"""Task API-29a (speed row 29): while a performance report records, every glass engine's renders are counted and, where the browser
has EXT_disjoint_timer_query_webgl2, timed on the graphics card; the report part 'GLASS ON THE GRAPHICS CARD' lists them.
python3 tools/ui-tests/taskAPI_29a.py [index.html]"""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
JS = r"""()=>{const c=document.createElement('canvas');c.id='apiGtT';c.style.cssText='position:fixed;left:0;top:0;width:400px;height:300px;z-index:99999';document.body.appendChild(c);
const g=AudioLabGlass.create(c,{level:'glass',maxDpr:1});if(g.mode!=='gl'){g.destroy();c.remove();return{mode:g.mode}}
const s=document.createElement('canvas');s.width=400;s.height=300;const x=s.getContext('2d');x.fillStyle='#f80';x.fillRect(50,50,200,100);g.setBackdrop(s);
g.addPanel({id:'p',rect:{x:20,y:20,w:200,h:150},radius:8,kind:'window'});g.render(0);const off=window.API29.st.E.find(E=>E.name==='#apiGtT').n;
window.API29.start();for(let i=1;i<=5;i++){g.updatePanel('p',{rect:{x:20+i,y:20,w:200,h:150}});g.render(i*16)}
return new Promise(res=>setTimeout(()=>{g.render(200);const L=window.API29.lines(),E=window.API29.st.E.find(E=>E.name==='#apiGtT');window.API29.st.on=false;g.destroy();c.remove();res({mode:'gl',off,n:E.n,ext:!!E.X,L})},1500))}"""
with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1300, 'height': 900}); pg = ctx.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLabGlass&&window.API29&&window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(2000)
    r = pg.evaluate(JS)
    if r.get('mode') != 'gl': print('skip: no WebGL2 here (', r, ')')
    else:
        ok(r['off'] == 0, 'not recording: renders not counted', r)
        ok(r['n'] == 6, 'recording: 6 renders counted', r)
        txt = '\n'.join(r['L']); print(txt)
        ok('GLASS ON THE GRAPHICS CARD' in txt and '#apiGtT: 6 renders' in txt, 'report part lists the engine', txt)
        ok(('GPU ' in txt or 'no timer results' in txt) if r['ext'] else 'no GPU timer queries' in txt, 'timer state reported', txt)
    ok(not errs, 'no page errors', errs)
    b.close()
print('PASS' if not FAIL else 'FAIL: ' + ', '.join(FAIL)); sys.exit(1 if FAIL else 0)
