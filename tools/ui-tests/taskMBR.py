#!/usr/bin/env python3
# for: task MBR
"""Task MBR (16 Dec 2026): picture hides when the Master is short, frames are holes in the grain, pan lines are visible.
   python3 tools/ui-tests/taskMBR.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if '/* ===== task MBR (' not in SRC:
    print('task MBR is not in this index.html yet: nothing to test'); sys.exit(0)
root = os.path.dirname(os.path.abspath(F)) or '.'
ARGS = ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
UI0 = {"order": ["arr", "fx", "tr", "map"], "splash": False, "lat3": 1, "glassChecked": 1, "wsShow": False, "p1pAuto": False, "scale": 100, "scaleAuto": False, "pm": {"on": True, "st": 2, "user": True}, "mxs": {"cab": False}, "mxView": "stereo"}
INIT = "(()=>{if(!sessionStorage.getItem('mbr')){sessionStorage.setItem('mbr','1');localStorage.setItem('audiolab-ui',%s)}})();" % json.dumps(json.dumps(UI0))
def app(r):
    u = r.request.url.split('?')[0].replace('https://app.test/', '')
    if u == 'index.html': return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
    f = os.path.join(root, u)
    if os.path.isfile(f): return r.fulfill(status=200, body=open(f, 'rb').read())
    return r.fulfill(status=404, body=b'')
GEO = """()=>{const m=document.querySelector('#mixWin .mx.master'),r=m.getBoundingClientRect(),s=m.offsetHeight?r.height/m.offsetHeight:1,v=m.querySelector('.mxvw'),b=m.querySelector(':scope>.mxb'),
 p=document.querySelector('#mixWin .mx:not(.master) .mxp[data-k=hp]'),pp=p&&p.querySelector('.pnsP'),pc=p&&p.querySelector('.pnsC');
 return {pic:Math.round(v.getBoundingClientRect().height/s),no:v.classList.contains('mbrNo'),gap:Math.round((r.bottom-b.getBoundingClientRect().bottom)/s),side:Math.round((b.getBoundingClientRect().left-r.left)/s),
  pw:pp?pp.getBoundingClientRect().width:0,cw:pc?pc.getBoundingClientRect().width:0,pinfo:pp?getComputedStyle(pp).backgroundColor:''}}"""
with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=ARGS, executable_path=os.environ.get('CHROME') or None)
    pg = b.new_context(viewport={'width': 1600, 'height': 1000}).new_page()
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e))); pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(app))
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1500)
    R = lambda e: pg.evaluate("e=>AudioLab.run(e)", e)
    R("openDemoFractals()"); pg.wait_for_timeout(2500); R("openMixer()"); pg.wait_for_timeout(2500)
    g = pg.evaluate(GEO)
    ok(g['pic'] >= 100 or g['no'], 'picture is big or gone', g)
    ok(g['gap'] >= g['side'] - 1, 'bottom gap is at least the side gap', g)
    ok(g['pw'] >= 1.5 and g['cw'] >= .9, 'pan lines have a visible width', g)
    n = pg.evaluate("()=>window.LSP_HOOKS&&LSP_HOOKS.map?LSP_HOOKS.map().filter(m=>/mxp|canvas\\.mxv|mxvw/.test(m[0])).length:-1")
    ok(n >= 2, 'pan screen and picture are sunk-in screens in the light engine', n)
    # force a short Master: shrink the Mixer window
    R("(()=>{const w=document.getElementById('mixWin');const m=w.querySelector('.mx.master');m.style.maxHeight='372px';m.style.height='372px';mxFit()})()"); pg.wait_for_timeout(800)
    g2 = pg.evaluate(GEO)
    ok(g2['no'] or g2['pic'] >= 100, 'short Master: picture gone or big', g2)
    ok(g2['gap'] >= g2['side'] - 1, 'short Master: bottom gap kept', g2)
    for Hm in (340, 400, 470, 560):
        pg.evaluate("h=>{const m=document.querySelector('#mixWin .mx.master');m.style.height=h+'px';m.style.maxHeight=h+'px'}", Hm); pg.wait_for_timeout(900)
        g3 = pg.evaluate("()=>{const m=document.querySelector('#mixWin .mx.master'),a=m.querySelector(':scope>.mxmon').getBoundingClientRect(),b=m.querySelector(':scope>.mxb').getBoundingClientRect(),s=m.getBoundingClientRect().height/m.offsetHeight;return {gap:Math.round((b.top-a.bottom)/s),pic:Math.round(m.querySelector('.mxvw').getBoundingClientRect().height/s)}}")
        ok(g3['gap'] <= 4, 'height %d: no dead space between Mono row and A/B' % Hm, g3)
    ok(not errs, 'no page errors', errs)
    b.close()
print('task MBR: ' + ('all ok' if not FAIL else 'FAILED')); sys.exit(1 if FAIL else 0)
