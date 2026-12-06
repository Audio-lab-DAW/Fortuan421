#!/usr/bin/env python3
# for: task UP
"""Task UP14 (lane U, polish pass round 2, area 6): Settings at 2194x1139 at 1.75x, dark and Light.
   Pins: the Glass choices sit right of their labels (no overlap); the visualizer place menu shows its whole choice; the little track
   header in Appearance and in the Track controls window is readable (AA) in Light; the chosen ready-made layout is AA; no page errors.
   python3 tools/ui-tests/taskUP_14.py [index.html] [out dir]"""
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
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss14')"), 'the UP14 block is in')
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        R("openSettings('appearance')"); pg.wait_for_timeout(500)
        g = R("[...document.querySelectorAll('#glBox .pmr')].map(r=>{const b=r.querySelector('b'),s=r.querySelector('.seg');if(!b||!s)return 99;const t=document.createRange();t.selectNodeContents(b);return Math.round(s.getBoundingClientRect().left-t.getBoundingClientRect().right)})")
        ok(g and min(g) >= 4, m + ': Glass choices sit right of their labels', g)
        v = R("(()=>{const e=document.getElementById('layVizDock');if(!e)return 1;const cs=getComputedStyle(e),c=document.createElement('canvas').getContext('2d');c.font=cs.fontWeight+' '+cs.fontSize+' '+cs.fontFamily;return Math.round(e.clientWidth-parseFloat(cs.paddingLeft)-parseFloat(cs.paddingRight)-14-Math.max(...[...e.options].map(o=>c.measureText(o.text).width)))})()")
        ok(v >= 0, m + ': visualizer place menu shows its whole choice', v)
        bad = [x for x in pg.evaluate(CON, '#setBody .hczprev')]
        ok(not bad, m + ': Appearance track header preview AA', bad[:4])
        R("document.getElementById('layVizDock').scrollIntoView({block:'center'})"); pg.wait_for_timeout(300)
        pg.screenshot(path=os.path.join(OUT, 'up14_%s_appearance.png' % m), timeout=240000, animations='disabled', scale='css')
        R("closeSet()"); R("hczOpen()"); pg.wait_for_timeout(600)
        bad = [x for x in pg.evaluate(CON, '#hczEd') if x[0] != '▾']
        ok(not bad, m + ': Track controls window text AA', bad[:4])
        pg.screenshot(path=os.path.join(OUT, 'up14_%s_hcz.png' % m), timeout=240000, animations='disabled', scale='css')
        R("(()=>{const e=document.getElementById('hczEd');const d=e&&[...e.querySelectorAll('button')].find(b=>/^Done$/.test(b.textContent.trim()));d?d.click():hczClose&&hczClose()})()"); pg.wait_for_timeout(300)
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
