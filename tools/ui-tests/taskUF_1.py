#!/usr/bin/env python3
# for: task UF1
"""Task UF1 (lane U): the Performance screen opens from the CPU and latency read-outs, shows both engines, Copy report.
   python3 tools/ui-tests/taskUF_1.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
FAIL = []; N = [0]
def ok(c, m, d=''):
    N[0] += 1; print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); pg = ctx.new_page(); logs = []
    pg.on('console', lambda m: logs.append(m.type + ': ' + m.text[:200]) if m.type == 'error' and 'fetching the script' not in m.text else None)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("typeof UF_HOOKS.perf.open")=='function', 'hook UF_HOOKS.perf')
    pg.click('#cpuV'); pg.wait_for_timeout(700)
    ok(R("!document.getElementById('ufPerf').hidden"), 'a click on the CPU read-out opens the Performance screen')
    ok(R("document.getElementById('set').hidden!==false"), 'Settings did not open')
    pg.click('#ufpX'); pg.wait_for_timeout(200)
    ok(R("document.getElementById('ufPerf').hidden"), 'Close closes it')
    pg.click('#latV'); pg.wait_for_timeout(700)
    ok(R("!document.getElementById('ufPerf').hidden") and R("document.getElementById('set').hidden!==false"), 'a click on the latency read-out opens it too, not Settings')
    t = R("UF_HOOKS.perf.report()")
    ok(t.split('\n')[1].startswith('Setup: Fortuan 4:2:1 ' + R("VERSION")), 'report starts with the setup line', t.split('\n')[1])
    ok('Heaviest tracks' in t and 'Heaviest devices' in t and 'Recent dropouts' in t and 'Web engine:' in t, 'report has the sections')
    # a dropout: the watcher names it with what happened just before
    pg.click('#ufpEng'); R("CPU.drop=(CPU.drop|0)+1"); pg.wait_for_timeout(1300)
    ok(R("UF_HOOKS.perf.drops.length")>=1 and 'web engine dropout' in R("UF_HOOKS.perf.report()"), 'a dropout is logged', R("JSON.stringify(UF_HOOKS.perf.drops.slice(-1))"))
    # 421Brain on (faked numbers as task NB's status gives them)
    FK=("NBE.on=true;NBE.info={version:'alengine 0.48'};NBE.st={device:'MacBook Pro Speakers',rate:48000,buffer:256,renderAvgMicroseconds:1200,renderWorstMicroseconds:4100,overloads:2,deviceLatencyFrames:512,ringLatencyFrames:960,playing:true,ring:{ranEmpty:1,droppedTimes:0},protect:{nonFinite:0}};")
    R(FK+"UF_HOOKS.perf.drops.length=0;UFP.last=null;ufpWatch();NBE.st.overloads=3;ufpWatch();ufpFill()")
    ok('421Thalamus 0.48' in R("document.getElementById('ufpEng').textContent"), '421Brain shown as the playing engine')
    tx = R(FK+"ufpFill();document.getElementById('ufpA').textContent")
    ok('23 % avg' in tx and '= 30.7 ms' in tx and 'Overloads' in tx, '421Brain load, latency chain and overloads shown', tx[:200])
    t = R(FK+"NBE.st.overloads=3;UF_HOOKS.perf.report()")
    ok('421Thalamus 0.48 (native)' in t and '48 kHz' in t and 'buffer 256' in t and '421Thalamus overload' in t, 'report: native setup and its overload', t[-700:])
    R("UF_HOOKS.costs=()=>({tracks:[['Kick',3.2]],devices:[['Kick > Drive',2.1]],src:'test hook'})"); R(FK+"ufpFill()")
    ok('Kick > Drive' in R("document.getElementById('ufpD').textContent") and 'Kick > Drive' in R("UF_HOOKS.perf.report()"), 'UF_HOOKS.costs feeds the lists')
    R("UF_HOOKS.costs=null")
    R(FK+"ufpFill()"); pg.screenshot(path=os.path.join(OUT, 'uf1_dark.png'))
    try:
        R("(()=>{const L=TM_HOOKS.list().find(x=>x.modes.includes('light'));lfTmPick(L.id,'light')})()"); pg.wait_for_timeout(900); R(FK+"ufpFill()")
    except Exception as e: ok(False, 'light theme', e)
    ok(R("TM_HOOKS.mode()")=='light', 'light theme on')
    pg.screenshot(path=os.path.join(OUT, 'uf1_light.png'))
    R("NBE.on=false;NBE.st=null")
    pg.click('#ufpSet'); pg.wait_for_timeout(600)
    ok(R("document.getElementById('ufPerf').hidden") and R("document.getElementById('set').hidden===false"), 'Settings… opens Settings')
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
