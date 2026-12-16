#!/usr/bin/env python3
# for: task MPD
"""Task MPD (16 Dec 2026): the Master picture is drawn on its own canvas above the master strip, pan screens have a frame when silent.
   python3 tools/ui-tests/taskMPD.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if '/* ===== task MPD (' not in SRC:
    print('task MPD is not in this index.html yet: nothing to test'); sys.exit(0)
root = os.path.dirname(os.path.abspath(F)) or '.'
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
UI0 = {"order": ["arr", "fx", "tr", "map"], "splash": False, "lat3": 1, "glassChecked": 1, "wsShow": False, "p1pAuto": False, "scale": 100, "scaleAuto": False, "pm": {"on": True, "st": 2, "user": True}, "mxs": {"cab": False}, "mxView": "stereo"}
INIT = "(()=>{if(!sessionStorage.getItem('mpd')){sessionStorage.setItem('mpd','1');localStorage.setItem('audiolab-ui',%s)}})();" % json.dumps(json.dumps(UI0))
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
def app(r):
    u = r.request.url.split('?')[0].replace('https://app.test/', '')
    if u == 'index.html': return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
    f = os.path.join(root, u)
    if os.path.isfile(f): return r.fulfill(status=200, body=open(f, 'rb').read())
    return r.fulfill(status=404, body=b'')
with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=ARGS, executable_path=os.environ.get('CHROME') or None)
    pg = b.new_context(viewport={'width': 1600, 'height': 1000}).new_page()
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e))); pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(app))
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1500)
    R = lambda e: pg.evaluate("e=>AudioLab.run(e)", e)
    R("openDemoFractals()"); pg.wait_for_timeout(2500); R("openMixer()"); pg.wait_for_timeout(2500)
    d = json.loads(R("JSON.stringify((()=>{const c=document.querySelector('#mixWin .mx.master canvas.mxv');return {w:c.width,h:c.height,op:getComputedStyle(c).opacity,ov:MXC.r.has(c)}})())"))
    ok(d['w'] > 20 and d['h'] > 20 and d['op'] == '1', 'Master picture has its own drawn canvas, visible', d)
    px = R("(()=>{const c=document.querySelector('#mixWin .mx.master canvas.mxv'),g=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let n=0;for(let i=3;i<g.length;i+=4)if(g[i])n++;return n})()")
    ok(px > 100, 'Master picture canvas has pixels', px)
    f = R("getComputedStyle(document.querySelector('#mixWin .mx:not(.master) .mxp[data-k=\"hp\"]')).backgroundImage.indexOf('svg')>0")
    ok(not f, 'pan screen has no arcs (task PSL)')
    ok(not errs, 'no page errors', errs)
    b.close()
print('task MPD: ' + ('all ok' if not FAIL else 'FAILED')); sys.exit(1 if FAIL else 0)
