#!/usr/bin/env python3
# for: v0.904 (task API-15a; API 7 Dec: no index.html commit names API-15a, so the gate skipped this test)
"""Task API-15a (speed row 15): the glass engine's flats pyramid is built only around the faces that read it (stats.flatCut),
and over the whole canvas when such a face covers most of it. python3 tools/ui-tests/taskAPI_15a.py [index.html]"""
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
JS = r"""()=>{const c=document.createElement('canvas');c.style.cssText='position:fixed;left:0;top:0;width:1200px;height:800px;z-index:99999';document.body.appendChild(c);
const s=document.createElement('canvas');s.width=600;s.height=400;const x=s.getContext('2d');x.fillStyle='#246';x.fillRect(0,0,600,400);x.fillStyle='#f80';x.fillRect(100,50,300,200);
const m=document.createElement('canvas');m.width=40;m.height=160;const y=m.getContext('2d');y.fillStyle='#0f0';y.fillRect(0,40,40,120);
const g=AudioLabGlass.create(c,{level:'glass',maxDpr:1});if(g.mode!=='gl')return{mode:g.mode};
g.setBackdrop(s);g.setFlat('m',{rect:{x:100,y:100,w:40,h:160},source:m});g.addPanel({id:'f',rect:{x:90,y:90,w:80,h:240},radius:8,kind:'window',over:'flats'});
g.render(0);g.render(1000);const a=Object.assign({},g.stats);
g.updatePanel('f',{rect:{x:0,y:0,w:1200,h:800}});g.markFlatDirty('m');g.render(2000);g.render(3000);const b=Object.assign({},g.stats);g.destroy();c.remove();
return{mode:'gl',a:{fp:a.flatPyramids||0,cut:a.flatCut||0},b:{fp:b.flatPyramids||0,cut:b.flatCut||0}}}"""
with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1300, 'height': 900}); pg = ctx.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLabGlass&&window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(2000)
    r = pg.evaluate(JS)
    if r.get('mode') != 'gl':
        print('skip: no WebGL2 here (', r, ')')
    else:
        ok(r['a']['fp'] >= 1 and r['a']['cut'] >= 1, 'small face over flats: flats pyramid cut to the face', r)
        ok(r['b']['fp'] > r['a']['fp'] and r['b']['cut'] == r['a']['cut'], 'face over the whole canvas: whole pyramid', r)
    ok(not errs, 'no page errors', errs)
    b.close()
print('PASS' if not FAIL else 'FAIL: ' + ', '.join(FAIL)); sys.exit(1 if FAIL else 0)
