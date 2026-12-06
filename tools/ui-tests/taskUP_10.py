#!/usr/bin/env python3
# for: task UP
"""Task UP10 (lane U, polish pass round 2, area 2): in Light the headers' pan and knob read-outs take the theme ink like the track
   name (they kept the dark theme's light grey, about 1.3:1 on the cream header); dark theme unchanged. 2194x1139 at 1.75x.
   python3 tools/ui-tests/taskUP_10.py [index.html] [out dir]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
RD = """(()=>[...document.querySelectorAll('#hdrin .hdr')].slice(0,8).flatMap(h=>[...h.querySelectorAll('.hpd output,.kn output')].filter(e=>e.getBoundingClientRect().width>0).map(e=>[h.classList.contains('sel'),getComputedStyle(e).color,getComputedStyle(h.querySelector('.nm')).color])))()"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss10')"), 'the UP10 block is in')
    R("V.th=70;renderHeaders();drawArr()"); pg.wait_for_timeout(300)
    d = R(RD); ok(d and all(c == 'rgb(207, 211, 219)' for s, c, n in d if not s), 'dark: the read-outs keep their light grey', d[:3])
    R(LIGHT); pg.wait_for_timeout(700)
    for th in (46, 70, 114):
        R("V.th=%d;renderHeaders();drawArr()" % th); pg.wait_for_timeout(300)
        d = R(RD); ok(bool(d) or th == 46, 'light %d px: read-outs found' % th, len(d))
        bad = [x for x in d if x[1] != x[2]]; ok(not bad, 'light %d px: the read-outs take the same ink as the track name' % th, bad[:3])
    cr = R("(()=>{const cs=getComputedStyle(document.documentElement),L=uvLum(cs.getPropertyValue('--tm-lane0')),I=uvLum(cs.getPropertyValue('--tm-ink'));return (Math.max(L,I)+.05)/(Math.min(L,I)+.05)})()")
    ok(R("document.documentElement.classList.contains('uvink')") and cr >= 4.5, 'light: the ink is AA on the lane colour', cr)
    R("V.th=70;renderHeaders();drawArr()"); pg.wait_for_timeout(300)
    pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up10_hdr_light.png'), clip={'x': 0, 'y': 60, 'width': 420, 'height': 420})
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
