#!/usr/bin/env python3
# for: task WSL
"""Task WSL: closing the last project tab opens the start screen over a fresh empty project; X/Esc returns to the normal view.
   python3 tools/ui-tests/taskWSL.py [index.html]"""
import sys, os, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
CHROME = os.environ.get('AL_CHROME', '/usr/bin/google-chrome')
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!localStorage.getItem('audiolab-ws-test')){localStorage.setItem('audiolab-ws-test','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,wsShow:false}))}"
ud = tempfile.mkdtemp(prefix='wsl')
with sync_playwright() as p:
    ctx = p.chromium.launch_persistent_context(ud, executable_path=CHROME, args=ARGS, viewport={'width': 1600, 'height': 1000})
    ctx.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    ctx.add_init_script(INIT)
    errs = []
    pg = ctx.new_page(); pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version&&window.WS_HOOKS", timeout=120000); pg.wait_for_timeout(2500)
    ev = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(ev("PJ.list.length")==1, 'one tab at start', ev("PJ.list.length"))
    pg.keyboard.press('Escape'); pg.wait_for_timeout(500)
    id0 = ev("PJ.list[0].id")
    # make it a non-blank, saved project so no prompt appears
    ev("{const p=curP();p.wsBlank=0;p.dirty=false;p.file='x.421';renderTabs()}")
    pg.evaluate("()=>document.querySelector('#ptl [data-x]').click()"); pg.wait_for_timeout(600)
    # choose "Don't save" then confirm delete via buttons
    for lab in ["Don’t save", "Delete project"]:
        pg.get_by_role('button', name=lab).first.click(); pg.wait_for_timeout(500)
    pg.wait_for_timeout(800)
    ok(ev("PJ.list.length")==1 and ev("PJ.list[0].id")!=id0 and ev("PJ.cur")==ev("PJ.list[0].id"), 'fresh empty project replaced the closed one', ev("PJ.list.map(p=>p.name)"))
    ok(ev("WS_HOOKS.isOpen()"), 'start screen opened')
    pg.keyboard.press('Escape'); pg.wait_for_timeout(500)
    ok(not ev("WS_HOOKS.isOpen()"), 'Esc closes the start screen')
    # blank last tab closes straight to the start screen
    pg.evaluate("()=>document.querySelector('#ptl [data-x]').click()"); pg.wait_for_timeout(800)
    ok(ev("WS_HOOKS.isOpen()") and ev("PJ.list.length")==1, 'closing a blank last tab opens start screen with no prompt')
    ok(not errs, 'no page errors', errs)
    ctx.close()
print('FAIL' if FAIL else 'PASS'); sys.exit(1 if FAIL else 0)
