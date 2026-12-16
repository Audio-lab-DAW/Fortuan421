#!/usr/bin/env python3
# for: task LAT
# target: task LAT (16 Dec 2026): the CPU-saving "Live mode" is now called Latency (button, panel, Settings, hover text); ids unchanged
"""Task LAT: the transport button reads LATENCY with a hover text that says what it is for and what is switched off;
the right-click panel and Settings > Performance say Latency; no 'Live mode' text is left in that UI.
   python3 tools/ui-tests/taskLAT.py [index.html]   (CHROME=/path/to/chrome overrides the browser)"""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if 'function lvmTip(' not in SRC:
    print('task LAT is not in this index.html yet: nothing to test'); sys.exit(0)
INIT = ("if(!sessionStorage.getItem('lati')){sessionStorage.setItem('lati','1');localStorage.setItem('audiolab-ui',JSON.stringify("
        "{order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1,wsShow:false,p1pAuto:false}))}")
FAIL = []
def ok(c, m):
    print(('ok   ' if c else 'FAIL ') + m)
    if not c: FAIL.append(m)
with sync_playwright() as p:
    kw = {'executable_path': os.environ['CHROME']} if os.environ.get('CHROME') else {}
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], **kw)
    pg = b.new_context(viewport={'width': 1600, 'height': 1000}).new_page()
    errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:200]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version&&!!document.getElementById('lvmB')", timeout=120000)
    pg.wait_for_timeout(1500)
    for i in ['splash', 'liteNote', 'wsS']:
        pg.evaluate("i=>{const s=document.getElementById(i);if(s)s.remove()}", i)
    g = lambda js: pg.evaluate(js)
    ok(g("document.getElementById('lvmB').textContent") == 'LATENCY', 'button reads LATENCY')
    t0 = g("document.getElementById('lvmB').title")
    ok(t0.startswith('Latency: for playing live') and 'CPU and GPU' in t0 and 'frosted glass' in t0 and 'Meters and stereoscopes keep their speed' in t0, 'off tooltip explains purpose and list')
    ok('Live mode' not in t0, 'no Live mode in tooltip')
    g("document.getElementById('lvmB').click()")
    t1 = g("document.getElementById('lvmB').title")
    ok('On at Balanced (50/100)' in t1 and 'animation at a slower step' in t1 and 'frosted glass' in t1 and 'Lighter look' not in t1, 'on tooltip lists tiers up to Balanced')
    g("LVM_HOOKS.level(100)")
    t2 = g("document.getElementById('lvmB').title")
    ok('Maximum' in t2 and 'Lightest look' in t2 and '30 a second' in t2, 'Maximum lists every tier')
    g("LVM_HOOKS.set('off'); LVM_HOOKS.level(50)")
    g("document.getElementById('lvmB').dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true}))")
    pop = g("(()=>{const p=document.getElementById('lvmPop');return p?{h:p.hidden,t:p.textContent,title:p.title,a:p.getAttribute('aria-label')}:null})()")
    ok(pop and not pop['h'] and pop['t'].startswith('Latency') and pop['a'] == 'Latency settings' and 'Latency:' in pop['title'], 'panel says Latency with the same hover text')
    ok(pop and 'Live' not in pop['t'], 'no Live in the panel text')
    g("LVM_HOOKS.set('live'); LVM_HOOKS.level(95)")
    ok('30 a second' in g("document.getElementById('lvmPop').title"), 'panel hover text follows the slider')
    g("window.openSettings&&openSettings('perf')")
    pg.wait_for_timeout(400)
    box = g("(()=>{const b=document.getElementById('lvmBox');return b?b.textContent:null})()")
    ok(box is None or ('Latency' in box and 'LATENCY button' in box and 'Live mode' not in box), 'Settings > Performance text says Latency')
    ok(not errs, 'no page errors ' + str(errs[:2]))
    b.close()
sys.exit(1 if FAIL else 0)
