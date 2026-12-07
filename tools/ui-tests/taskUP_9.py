#!/usr/bin/env python3
# for: task UP
"""Task UP9 (lane U, polish pass round 2, area 1): the transport bar, the top bar and the Performance screen at 2194x1139 at 1.75x,
   dark and Light. Pins: with Performance mode off, the Settings slider names reach AA (gate of 5 Dec); no internal task name ("(task ...)") in visible text, titles or labels of the app and the Performance screen,
   nor in the report; the Performance screen's "Heaviest tracks" head stays on one line; top bar, transport bar and Performance text
   AA and not cut off; no page errors.
   python3 tools/ui-tests/taskUP_9.py [index.html] [out dir]"""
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
# for: task API-UP15b (7 Dec): the start-up glass check (fps < 45 on a slow runner) switches to light glass and shows a notice mid-test: mark it done
# for: task API-UP15c (7 Dec): the app reads saved UI only when it has a 4-entry 'order', so glassChecked needs it (default order)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))}"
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
    SC = "()=>{const o=new Set();for(const e of document.querySelectorAll('body *')){if(e.closest('script,style'))continue;const t=[...e.childNodes].filter(n=>n.nodeType===3).map(n=>n.textContent).join(' ');for(const v of [t,e.getAttribute('title')||'',e.getAttribute('aria-label')||'']){if(/\\(task [A-Z]/.test(v))o.add((e.id||e.tagName)+': '+v.trim().slice(0,100))}}return [...o]}"
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        bad = pg.evaluate(CON, '#ptabs,#tr')
        ok(not bad, m + ': top bar and transport bar text is AA and not cut off', bad)
        R("UF_HOOKS.perf.open()"); pg.wait_for_timeout(1200)
        ok(not pg.evaluate(SC), m + ': no task names in visible text', pg.evaluate(SC))
        h = R("(()=>{const e=document.querySelector('#ufpC h4');if(!e)return null;const lh=parseFloat(getComputedStyle(e).lineHeight)||16;return [Math.round(e.getBoundingClientRect().height),Math.round(lh*1.6)]})()")
        ok(h and h[0] <= h[1], m + ': "Heaviest tracks" head on one line', h)
        c = R("(()=>{const c=UF_HOOKS.costs&&UF_HOOKS.costs();return c?c.src:''})()") or ''
        ok('(task' not in c, m + ': the report names the engine without a task name', c)
        bad = pg.evaluate(CON, '#ufPerf')
        ok(not bad, m + ': Performance screen text is AA and not cut off', bad)
        pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up9_perf_%s.png' % m))
        R("UF_HOOKS.perf.close()"); pg.wait_for_timeout(300)
        R("(()=>{pmSetOn(false);openSettings('perf');return 1})()"); pg.wait_for_timeout(900)
        off = R("document.querySelector('#setBody section[data-page=perf]').classList.contains('pmoff')")
        bad = pg.evaluate(CON, '#setBody section[data-page=perf] .pmsl')
        ok(off and not bad, m + ': Settings > Performance with the mode off: the slider names reach AA', [off, bad[:4]])
        pg.keyboard.press('Escape'); pg.wait_for_timeout(300)
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
