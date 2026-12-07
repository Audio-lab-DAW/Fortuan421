#!/usr/bin/env python3
# for: v0.904 (task API-1; API 7 Dec: no index.html commit names API-1, so the gate skipped this test)
"""Task API-1: notification history keeps everything (also update notices) with actions, and every toast/row has a source icon.
   python3 tools/ui-tests/taskAPI_1.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); pg = ctx.new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}try{wsClose()}catch(e){}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("OVN.log.length=0;for(const c of OVN.list.slice())ovnDrop(c);0")
    R("toast('The audio output changed to the built-in speakers.',{settings:'audio'});0")
    R("notify({text:'Lighter graphics keep Fortuan 4:2:1 smooth.',kind:'warn'});0")
    R("notify({text:'421Thalamus engine is ready.',kind:'done',action:{label:'Open it',run:()=>{window.__ran=1}}});0")
    R("updNote('<b>Fortuan 4:2:1 was updated to version 9.9</b><small>Your projects are back.</small><div><button data-u=\"ok\">OK</button><button data-u=\"new\">What is new</button></div>',50);0")
    n = R("[...document.querySelectorAll('#ovNt .ovn .apiIc svg')].length")
    ok(n >= 3, 'every toast has an icon', n)
    pg.screenshot(path=os.path.join(OUT, 'api1_toasts.png'), timeout=150000, animations='disabled')
    pg.wait_for_timeout(400)
    R("for(const c of OVN.list.slice())ovnDrop(c);0"); pg.wait_for_timeout(300)
    ok(R("document.querySelectorAll('#ovNt .ovn:not(.out)').length")==0, 'toasts gone')
    ok(R("OVN.log.filter(o=>/audio output changed|421Thalamus engine is ready|updated to version 9.9|Lighter graphics/.test(o.text)).length")>=4, 'history has all four', R("OVN.log.map(o=>o.text.slice(0,30))"))
    ok(R("OVN.log.some(o=>o.src==='update'&&o.go&&o.go.upd)"), 'update notice kept with its target')
    R("ovnLog();0"); pg.wait_for_timeout(300)
    R("OVN.log=OVN.log.filter(o=>/audio output changed|421Thalamus engine is ready|updated to version 9.9/.test(o.text));0")
    R("ovnLog();0"); pg.wait_for_timeout(300)
    rows = R("[...document.querySelectorAll('#ctxm.ovnLogM>button[data-i]')].map(b=>({t:b.textContent,svg:!!b.querySelector('.mic svg'),arr:!!b.querySelector('kbd')}))")
    ok(len(rows)==3 and all(r['svg'] for r in rows), 'every row has an icon', rows)
    ok(all(r['arr'] for r in rows ), 'rows with action have an arrow')
    pg.screenshot(path=os.path.join(OUT, 'api1_history.png'), timeout=150000, animations='disabled')
    R("window.updOpen=()=>{window.__upd=1};0")
    # newest first: row 1 is the update notice
    pg.evaluate("()=>document.querySelector('#ctxm.ovnLogM>button[data-i=\"1\"]').click()"); pg.wait_for_timeout(200)
    ok(R("window.__upd===1") or R("!!document.getElementById('updDlg')"), 'update row opens what is new')
    R("ovnLog();0"); pg.wait_for_timeout(200)
    pg.evaluate("()=>document.querySelector('#ctxm.ovnLogM>button[data-i=\"2\"]').click()"); pg.wait_for_timeout(200)
    ok(R("window.__ran===1"), 'action row runs its action')
    ok(not logs, 'no page errors', logs)
    b.close()
print('FAILED' if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
