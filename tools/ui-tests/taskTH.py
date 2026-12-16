#!/usr/bin/env python3
# for: task TH
"""Task TH (the user, 5 Dec 2026, 21:44: "Let's also rename 421Brain to 421Thalamus."): the native engine's shown name.
   With a stand-in 421Thalamus (NBE on, faked status, as taskUF_1 does): no visible text says 421Brain (the page's text, Settings > Audio
   with its engine line under the output, the Performance screen and both performance reports, the About window's Sound engine page),
   and 421Thalamus is on the engine setting. Code names (NBE, nb*, NB_HOOKS, alengine) stay.
   python3 tools/ui-tests/taskTH.py [index.html]"""
import sys
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
FAIL = []; N = [0]
def ok(c, m, d=''):
    N[0] += 1; print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
OLD, NEW = '421Brain', '421Thalamus'
FK = ("NBE.on=true;NBE.ready=true;NBE.info={version:'alengine 0.68'};NBE.st={device:'MacBook Pro Speakers',uid:'BuiltInSpeakerDevice',open:true,rate:48000,buffer:256,"
      "renderAvgMicroseconds:1200,renderWorstMicroseconds:4100,overloads:2,deviceLatencyFrames:512,ringLatencyFrames:960,playing:false,ring:{ranEmpty:1,droppedTimes:0},protect:{nonFinite:0}};")
with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); pg = ctx.new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    body = lambda: pg.evaluate("()=>document.body.innerText")
    ok(OLD not in body(), 'the page at start shows no 421Brain')
    # the engine setting: Settings > Audio with the engine on (its line under the output, the exclusive switch)
    R(FK + "const _s=NBE.st;Object.defineProperty(NBE,'st',{configurable:true,get:()=>_s,set(){}});openSettings('audio');0"); pg.wait_for_timeout(2600)   # the page's own poll clears st without an engine
    st = pg.evaluate("()=>{const s=document.getElementById('set');return s?s.innerText:''}")
    line = pg.evaluate("()=>{const e=document.getElementById('nbOutLine');return e?e.textContent:''}")
    ok(NEW in line, '421Thalamus on the engine setting (Settings > Audio, the line under the output)', line)
    ok(OLD not in st and OLD not in body(), 'Settings > Audio shows no 421Brain', st[:200])
    R("delete NBE.st;NBE.st=null;0")
    R("closeSettings&&closeSettings();0") if R("typeof closeSettings==='function'") else None
    # the Performance screen and its report
    R(FK + "UF_HOOKS.perf.open();ufpFill();0"); pg.wait_for_timeout(700)
    perf = pg.evaluate("()=>{const e=document.getElementById('ufPerf');return e?e.innerText:''}")
    ok(NEW in perf and OLD not in perf, 'the Performance screen names 421Thalamus, never 421Brain', perf[:200])
    rep = R(FK + "NBE.st.overloads=3;UF_HOOKS.perf.report()")
    ok(NEW in rep and OLD not in rep, 'the Performance screen\'s report: 421Thalamus', rep[-300:])
    ok(OLD not in body(), 'no 421Brain on the page with the Performance screen open')
    R("UF_HOOKS.perf.close&&UF_HOOKS.perf.close();0") if R("!!(UF_HOOKS.perf&&UF_HOOKS.perf.close)") else pg.evaluate("()=>{const x=document.getElementById('ufpX');if(x)x.click()}")
    # the performance report (Copy report): its setup line and the engine's numbers line
    lt = R("(async()=>{" + FK + "const r=await ltpReport();return typeof r==='string'?r:JSON.stringify(r)})()")
    ok(NEW in lt and OLD not in lt, 'the performance report names 421Thalamus', [l for l in lt.split('\\n') if 'Thalamus' in l][:2] or lt[:300])
    # About: the Sound engine page
    R("UI.abaX=false;showAbout();0"); pg.wait_for_timeout(1300)
    pg.evaluate("()=>{const t=document.getElementById('ab2dTabE');if(t)t.click()}"); pg.wait_for_timeout(600)
    ab = pg.evaluate("()=>{const e=document.getElementById('ab2eP');return e?e.innerText:''}")
    ok(NEW in ab and OLD not in ab, 'About > Sound engine: 421Thalamus, the native engine', ab[:200])
    ok(OLD not in body(), 'no 421Brain on the page with About open')
    # code names stay
    ok(R("typeof nbToggle==='function'&&typeof NBE==='object'&&typeof nbApi==='function'"), 'code names NBE, nbToggle, nbApi unchanged')
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d/%d passed' % (N[0] - len(FAIL), N[0])); sys.exit(1 if FAIL else 0)
