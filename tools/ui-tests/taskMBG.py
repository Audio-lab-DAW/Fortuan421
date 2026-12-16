#!/usr/bin/env python3
# for: task MBG
"""Task MBG (16 Dec 2026): Master picture is taller, rows under the fader are packed, nothing overflows.
   python3 tools/ui-tests/taskMBG.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if '/* ===== task MBG (' not in SRC:
    print('task MBG is not in this index.html yet: nothing to test'); sys.exit(0)
root = os.path.dirname(os.path.abspath(F)) or '.'
ARGS = ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
def run(sc, compact, off):
    UI0 = {"order": ["arr", "fx", "tr", "map"], "splash": False, "lat3": 1, "glassChecked": 1, "wsShow": False, "p1pAuto": False, "scale": sc, "scaleAuto": False, "pm": {"on": True, "st": 2, "user": True}, "mxs": {"cab": False}, "mxView": "stereo"}
    if compact: UI0["mxCompact"] = True; UI0["mxCmpMan"] = True
    if off: UI0["mbgX"] = False
    INIT = "(()=>{if(!sessionStorage.getItem('mbg')){sessionStorage.setItem('mbg','1');localStorage.setItem('audiolab-ui',%s)}})();" % json.dumps(json.dumps(UI0))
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
        d = pg.evaluate("""()=>{const m=document.querySelector('#mixWin .mx.master'),r=m.getBoundingClientRect(),o={};for(const c of m.children){const q=c.getBoundingClientRect();if(q.height)o[c.className.split(' ')[0]]=[Math.round(q.top-r.top),Math.round(q.height)]}o.H=Math.round(r.height);o.cmp=document.getElementById('mixWin').classList.contains('mxcmp');return o}""")
        b.close()
    return d, errs
for sc, cmp in ((100, False), (125, False), (100, True)):
    new, e = run(sc, cmp, False); old, _ = run(sc, cmp, True)
    tag = 'scale %d%s' % (sc, ' compact' if cmp else '')
    ok(new['mxvw'][1] >= old['mxvw'][1] + (10 if cmp else 25), tag + ': picture taller', (old['mxvw'], new['mxvw']))
    ok(new['mxf'][1] == old['mxf'][1], tag + ': fader keeps its height', (old['mxf'], new['mxf']))
    last = new['mxb']; ok(last[0] + last[1] <= new['H'], tag + ': bottom row inside the strip', new)
    ok(not e, tag + ': no page errors', e)
print('task MBG: ' + ('all ok' if not FAIL else 'FAILED')); sys.exit(1 if FAIL else 0)
