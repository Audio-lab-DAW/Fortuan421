#!/usr/bin/env python3
# for: task MSS
"""Task MSS (16 Dec 2026): the Master strip's stereoscope is a copy of the bottom-left (Map strip) one, drawn in the same frame and at the
   same rate. python3 tools/ui-tests/taskMSS.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if '/* ===== task MSS (' not in SRC:
    print('task MSS is not in this index.html yet: nothing to test'); sys.exit(0)
root = os.path.dirname(os.path.abspath(F)) or '.'
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
UI0 = {"order": ["arr", "fx", "tr", "map"], "splash": False, "lat3": 1, "glassChecked": 1, "wsShow": False, "p1pAuto": False, "scale": 100, "scaleAuto": False, "pm": {"on": True, "st": 2, "user": True}, "mxs": {"cab": False}, "mxView": "stereo", "mbrX": False}
INIT = "(()=>{if(!sessionStorage.getItem('mss')){sessionStorage.setItem('mss','1');localStorage.setItem('audiolab-ui',%s)}})();" % json.dumps(json.dumps(UI0))
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
def app(r):
    u = r.request.url.split('?')[0].replace('https://app.test/', '')
    if u == 'index.html': return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
    f = os.path.join(root, u)
    if os.path.isfile(f): return r.fulfill(status=200, body=open(f, 'rb').read())
    return r.fulfill(status=404, body=b'')
with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=ARGS, executable_path=os.environ.get('CHROME') or None)
    pg = b.new_context(viewport={'width': 1800, 'height': 1300}).new_page()
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e))); pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(app))
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1500)
    R = lambda e: pg.evaluate("e=>AudioLab.run(e)", e)
    R("openDemoFractals()"); pg.wait_for_timeout(2500); R("openMixer()"); pg.wait_for_timeout(2000)
    st = lambda: json.loads(R("JSON.stringify(MSS_HOOKS.stat())"))
    pg.keyboard.press('Space'); pg.wait_for_timeout(600)
    s0 = st(); pg.wait_for_timeout(2000); s1 = st()
    print('stat', s0, s1, 'LFMV.on', R("LFMV.on"), R("(()=>{const c=document.querySelector('#mixWin .mx.master canvas.mxv');return c.width+'x'+c.height})()"))
    ok(s1['on'], 'Master picture shows the stereoscope', s1)
    ok(s1['copy'] - s0['copy'] > 8 and s1['copy'] - s0['copy'] == s1['map'] - s0['map'], 'Master stereoscope gets a copy every time the bottom-left one draws while playing', [s0, s1])
    ok(s1['skipDots'] > 0, 'drawMixer no longer draws its own Master dots', s1)
    px = R("(()=>{const c=document.querySelector('#mixWin .mx.master canvas.mxv'),S=Math.min(c.width,c.height),d=c.getContext('2d').getImageData((c.width-S)/2,0,S,S).data;let n=0;for(let i=0;i<d.length;i+=4)if(d[i]+d[i+1]+d[i+2]>120)n++;return n})()")
    pg.screenshot(path='/tmp/mss_shot.png')
    ok(px > 30, 'Master square has bright stereoscope dots', px)
    # bottom-left strip hidden: the stand-in draws with the same renderer
    R("MSS.t=0;LFMV.on=false"); R("(()=>{const _v=lfMvVis;lfMvVis=function(){LFMV.on=false}})()")
    a0 = st(); pg.wait_for_timeout(1500); a1 = st()
    ok(a1['own'] - a0['own'] > 15 and a1['src'] == 'own', 'Map strip hidden: the stand-in keeps the Master stereoscope moving', [a0, a1])
    R("UI.mssOff=true"); pg.wait_for_timeout(300); ok(not st()['on'], 'UI.mssOff=true = old dots')
    ok(not errs, 'no page errors', errs)
    b.close()
print('task MSS: ' + ('all ok' if not FAIL else 'FAILED')); sys.exit(1 if FAIL else 0)
