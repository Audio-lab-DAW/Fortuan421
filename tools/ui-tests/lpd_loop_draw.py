# for: task LPD
"""Loop drawn on the ruler: starts after 2 px, follows the snap (min = one snap step), right-click cycle off -> remove.
  python3 tools/ui-tests/lpd_loop_draw.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
FAIL = []
def ok(c, m, i=''):
    print('ok   ' if c else 'FAIL ', m, i)
    if not c: FAIL.append(m)
with sync_playwright() as p:
    b = p.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--autoplay-policy=no-user-gesture-required']); pg = b.new_page(viewport={'width': 1600, 'height': 900}); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.add_init_script("if(!sessionStorage.getItem('l')){sessionStorage.setItem('l','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))}")
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.endswith('/') or r.request.url.endswith('index.html') else r.fulfill(status=404, body='')))
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=60000); pg.wait_for_timeout(2500)
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    R("(()=>{V.x=0;V.ppb=40;dirty=true;return 1})()"); pg.wait_for_timeout(300)
    geo = json.loads(R("(()=>{const r=arr.getBoundingClientRect();return JSON.stringify({l:r.left,t:r.top,x0:X0,ty:TY,ppb:V.ppb,vx:V.x})})()"))
    X = lambda beat: geo['l'] + geo['x0'] + (beat - geo['vx']) * geo['ppb']
    Y = geo['t'] + geo['ty'] + 12
    def draw(a, bb, steps=6, dy=0):
        R("(()=>{S.loopRange=null;S.loop=false;LPV=null;dirty=true;return 1})()")
        pg.mouse.move(X(a), Y); pg.mouse.down()
        for i in range(1, steps + 1): pg.mouse.move(X(a + (bb - a) * i / steps), Y + dy * i / steps)
        pg.mouse.up(); pg.wait_for_timeout(150)
        return json.loads(R("JSON.stringify([S.loopRange,S.loop])"))
    # 1 live: loop exists mid-drag, after 3 px
    R("(()=>{S.loopRange=null;S.loop=false;UI.arSnap='off';return 1})()")
    pg.mouse.move(X(8), Y); pg.mouse.down(); pg.mouse.move(X(8) + 3, Y + 1); pg.wait_for_timeout(100)
    ok(R("!!S.loopRange")==True, 'loop appears after 3 px of drag', R("JSON.stringify(S.loopRange)"))
    pg.mouse.move(X(12), Y + 8); pg.wait_for_timeout(100)
    ok(R("!!S.loopRange&&S.loopRange.b>11.9")==True, 'follows the mouse live even with vertical drift')
    pg.mouse.up()
    for snap, a, bb, want in [('off', 8.0, 8.4, 0.4), ('beat', 8.0, 9.2, 1), ('halfbar', 8.0, 10.2, 2), ('bar', 8.0, 12.3, 4), ('bar', 8.0, 11.0, 4), ('bar2', 8.0, 16.2, 8)]:
        R("(()=>{UI.arSnap='%s';UI.arSnapEv=false;return 1})()" % snap)
        lr, on = draw(a, bb)
        ok(lr is not None and abs((lr['b'] - lr['a']) - want) < (0.08 if snap == 'off' else 1e-6), f'snap {snap}: drawn {a}->{bb} gives length {want}', lr)
    # a drag of half a step still reacts at bar snap (>half bar rounds to one bar)
    R("(()=>{UI.arSnap='bar';return 1})()")
    lr, on = draw(8.0, 10.3)
    ok(lr is not None and abs(lr['b'] - lr['a'] - 4) < 1e-6, 'bar snap: 2.3 beats of drag already makes a 1-bar loop', lr)
    lr, on = draw(8.0, 8.9)
    ok(lr is None, 'bar snap: under half a bar makes no loop', lr)
    # right-click cycle
    R("(()=>{S.loopRange={a:8,b:16};S.loop=true;syncTransportUI();dirty=true;return 1})()"); pg.wait_for_timeout(200)
    pg.mouse.click(X(12), Y, button='right'); pg.wait_for_timeout(200)
    ok(R("S.loop")==False and R("!!S.loopRange")==True, 'right-click 1: loop off, bar stays')
    pg.mouse.click(X(12), Y, button='right'); pg.wait_for_timeout(200)
    ok(R("S.loopRange")==None and R("S.loop")==False, 'right-click 2: bar removed, not turned on')
    # whole-song loop (no range), like a fresh project
    R("(()=>{S.loopRange=null;S.loop=true;syncTransportUI();dirty=true;return 1})()"); pg.wait_for_timeout(200)
    pg.mouse.click(X(2), Y, button='right'); pg.wait_for_timeout(200)
    ok(R("S.loop")==False, 'whole-song loop: right-click turns it off')
    ok(R("document.querySelector('#ctxm')&&document.querySelector('#ctxm').offsetParent!==null")!=True, 'no menu left open')
    ok(not errs, 'no page errors', errs[:2])
    b.close()
print('FAILED' if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
