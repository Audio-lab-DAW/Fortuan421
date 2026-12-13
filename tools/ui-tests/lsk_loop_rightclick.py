# for: task LSK
"""Right-click on the loop band turns the loop off and opens no menu; Skip part is off (UI.skipX); a song with S.skipR loads and never skips.
  python3 tools/ui-tests/lsk_loop_rightclick.py [index.html]"""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
FAIL = []
def ok(c, m, i=''):
    print('ok   ' if c else 'FAIL ', m, i)
    if not c: FAIL.append(m)
with sync_playwright() as p:
    b = p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required']); pg = b.new_page(viewport={'width': 1600, 'height': 900}); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.add_init_script("if(!sessionStorage.getItem('l')){sessionStorage.setItem('l','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))}")
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.endswith('/') or r.request.url.endswith('index.html') else r.fulfill(status=404, body='')))
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=60000); pg.wait_for_timeout(2500)
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    R("(()=>{S.loopRange={a:4,b:12};S.loop=true;syncTransportUI();dirty=true;return 1})()"); pg.wait_for_timeout(300)
    geo = R("(()=>{const P=loopX(),r=arr.getBoundingClientRect();return JSON.stringify({x:r.left+(P.x1+P.x2)/2,y:r.top+TY+3})})()")
    import json; g = json.loads(geo)
    ok(R("S.loop")==True, 'loop is on before')
    pg.mouse.click(g['x'], g['y'], button='right'); pg.wait_for_timeout(300)
    ok(R("S.loop")==False, 'right-click turns the loop off')
    ok(R("!/Remove the loop|Skip this part|Loop off|Loop on/.test(ctxm.innerText)")==True, 'no loop menu opened')
    ok(R("!!S.loopRange")==True, 'the loop band is kept (only switched off)')
    ok(R("UI.skipX!==true && lgfSkipX()===null"), 'skip part is off')
    R("(()=>{S.skipR={a:2,b:6};dirty=true;return 1})()"); pg.wait_for_timeout(300)
    ok(R("lgfSkipX()===null"), 'a saved skip region shows no red band')
    R("(()=>{S.loop=false;pos=0;start();return 1})()"); pg.wait_for_timeout(2500)
    ok(R("curDisp()>=1.0")==True and R("LGF.skipArm")!=True, 'playback does not jump', R("curDisp()"))
    R("stop()")
    ok(not errs, 'no page errors', errs[:2])
    b.close()
print('FAILED' if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
