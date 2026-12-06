#!/usr/bin/env python3
# for: task UP
"""Task UP1 (lane U, polish pass area 1): the transport bar, the top bar and the Performance screen at 2194x1139 at 1.75x, dark and Light:
   no text under WCAG AA and no cut-off text there; the compact tempo (1280 wide) shows its whole number. Screenshots in the out dir.
   python3 tools/ui-tests/taskUP_1.py [index.html] [out dir]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
CON = open(os.path.join(H, '../feature-lab/up/up_contrast.js'), encoding='utf-8').read().split('*/', 1)[1]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
def page(p, w, h):
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': w, 'height': h}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    return b, pg, logs
with sync_playwright() as p:
    b, pg, logs = page(p, 2194, 1139)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss1')"), 'the UP1 styles are in')
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        bad = pg.evaluate(CON, '#ptabs,#tr')
        ok(not bad, m + ': top bar and transport bar text is AA and not cut off', bad)
        y = pg.evaluate("()=>document.getElementById('tr').getBoundingClientRect().top")
        pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up1_tr_%s.png' % m), clip={'x': 0, 'y': y - 4, 'width': 2194, 'height': 48})
        pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up1_top_%s.png' % m), clip={'x': 0, 'y': 0, 'width': 2194, 'height': 30})
        R("UF_HOOKS.perf.open()"); pg.wait_for_timeout(1200)
        bad = pg.evaluate(CON, '#ufPerf')
        ok(not bad, m + ': Performance screen text is AA and not cut off', bad)
        pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up1_perf_%s.png' % m))
        R("UF_HOOKS.perf.close()"); pg.wait_for_timeout(300)
    ok(not logs, 'no page errors', logs[:3])
    b.close()
    b, pg, logs = page(p, 1280, 860)
    t = pg.evaluate("()=>{const i=document.getElementById('bpm');return{tmc:i.parentElement.classList.contains('tmc'),sw:i.scrollWidth,cw:i.clientWidth,w:i.offsetWidth}}")
    ok(t['sw'] <= t['cw'] + 1 and t['w'] >= 30, 'at 1280 wide the tempo shows its whole number', t)
    y = pg.evaluate("()=>document.getElementById('tr').getBoundingClientRect().top")
    pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up1_tr_1280.png'), clip={'x': 0, 'y': y - 4, 'width': 1280, 'height': 48})
    ok(not logs, 'no page errors at 1280', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
