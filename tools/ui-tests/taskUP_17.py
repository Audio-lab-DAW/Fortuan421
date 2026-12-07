#!/usr/bin/env python3
# for: task UP
"""Task UP17 (lane U, polish pass round 3, area 1): the Performance screen at 2194x1139 at 1.75x, dark and Light.
   Pins: while the screen refresh rate is not measured yet, "Frames" and the copied report say "N fps", never "of ? fps";
   once it is known they say "N of H fps"; top bar, transport bar and Performance text AA and not cut off; no page errors.
   python3 tools/ui-tests/taskUP_17.py [index.html] [out dir]"""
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
    ok(R("typeof upFpsTx==='function'"), 'the UP17 block is in')
    FR = "(()=>{const e=[...document.querySelectorAll('#ufpE span')].find(s=>s.textContent==='Frames');return e?e.nextElementSibling.textContent:null})()"
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        R("UF_HOOKS.perf.open()"); pg.wait_for_timeout(1200)
        r = R("(()=>{const a=FPS.real,h=FPS.hz;FPS.real=0;FPS.hz=0;try{ufpFill();return ["+FR+",UF_HOOKS.perf.report()]}finally{FPS.real=a;FPS.hz=h}})()")
        ok(r[0] and '?' not in r[0] and r[0].endswith(' fps'), m + ': Frames without a measured rate read "N fps"', r[0])
        ok('of ? fps' not in r[1] and 'Screen: ' in r[1], m + ': the report without a measured rate has no "of ? fps"', [l for l in r[1].split('\n') if 'Screen' in l])
        r = R("(()=>{const a=FPS.real,h=FPS.hz;FPS.real=240;try{ufpFill();return "+FR+"}finally{FPS.real=a;FPS.hz=h}})()")
        ok(r and ' of 240 fps' in r, m + ': with a measured rate Frames read "N of 240 fps"', r)
        bad = pg.evaluate(CON, '#ufPerf,#ptabs,#tr')
        ok(not bad, m + ': Performance screen, top bar and transport text AA and not cut off', bad)
        # UP24 (API, 7 Dec): PR2's recording length picker takes the Record button's ink (it was navy on the dark glass face)
        pk = R("(()=>{const s=document.querySelector('#ufPerf .pr2c select'),b=document.getElementById('ufpRec');return s&&b?[getComputedStyle(s).color,getComputedStyle(b).color,s.value]:null})()")
        ok(pk and pk[0] == pk[1], m + ': the recording length picker reads like the Record button beside it (UP24)', pk)
        pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up17_perf_%s.png' % m))
        R("UF_HOOKS.perf.close()"); pg.wait_for_timeout(300)
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
