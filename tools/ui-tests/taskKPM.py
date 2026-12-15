#!/usr/bin/env python3
# for: task KPM
"""Task KPM: with the preset wheel (#dsmenu) open and the keyboard piano on, the
arrow keys belong to the wheel, every other key still plays notes.
   python3 tools/ui-tests/taskKPM.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
EXE = os.environ.get('CHROME') or None
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = ("if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');"
        "localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))}")
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + ((' ' + str(d)[:200]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)

with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS, executable_path=EXE)
    pg = b.new_context(viewport={'width': 1600, 'height': 1000}).new_page()
    errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
             if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R(r"""(()=>{const t=mkTrack('inst','plant','KPM');t.arm=true;t.inst.kOpen=true;S.tracks.push(t);selT=t.id;renderHeaders();renderFx();
      UI.kbPiano=true;UI.kbOff=false;window.__kpmOn=0;window.__kpmOct=0;
      window.__kpmL=()=>LIVE.size;})()""")
    pg.wait_for_timeout(300)
    def press(code, key):
        pg.evaluate("([c,k])=>{(document.activeElement||document.body).dispatchEvent(new KeyboardEvent('keydown',{code:c,key:k,bubbles:true,cancelable:true}))}", [code, key])
    n = lambda: R("window.__kpmL()")
    press('KeyA', 'a')
    pg.wait_for_timeout(300)
    ok(R(r"""(()=>{const s=document.querySelector('#fxin select[data-s="ipre"]');if(!s)return false;dsmOpen(s);return !!DSM.el})()"""), 'preset wheel opens')
    n0 = n()
    press('KeyS', 's'); press('KeyD', 'd')
    ok(n() == n0 + 2, 'letter keys still play while the wheel is open', n() - n0)
    pi0 = R("DSM.pi")
    press('ArrowDown', 'ArrowDown')
    ok(R("DSM.pi") != pi0 or R("DSM.G[DSM.gi].o.length")<2, 'arrow down still moves the wheel', R("DSM.pi"))
    n1 = n()
    press('ArrowUp', 'ArrowUp')
    ok(n() == n1, 'arrows do not play notes')
    ok(R("!!DSM.el"), 'wheel still open after letter keys')
    press('Enter', 'Enter')
    ok(R("!DSM.el"), 'Enter closes the wheel')
    ok(not errs, 'no page errors', errs)
    b.close()
print('FAILED' if FAIL else 'ALL OK')
sys.exit(1 if FAIL else 0)
