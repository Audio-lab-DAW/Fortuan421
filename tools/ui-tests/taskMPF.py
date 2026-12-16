#!/usr/bin/env python3
# for: task MPF
"""Task MPF (16 Dec 2026): the pinned Master stays in view whatever is selected; the Mixer window moves only by its tab.
   python3 tools/ui-tests/taskMPF.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if '/* ===== task MPF (' not in SRC:
    print('task MPF is not in this index.html yet: nothing to test'); sys.exit(0)
root = os.path.dirname(os.path.abspath(F)) or '.'
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
UI0 = {"order": ["arr", "fx", "tr", "map"], "splash": False, "lat3": 1, "glassChecked": 1, "wsShow": False, "p1pAuto": False, "scale": 100, "scaleAuto": False, "pm": {"on": True, "st": 2, "user": True}, "mxs": {"cab": False, "pin": 1}, "mxView": "stereo"}
INIT = "(()=>{if(!sessionStorage.getItem('mpf')){sessionStorage.setItem('mpf','1');localStorage.setItem('audiolab-ui',%s)}})();" % json.dumps(json.dumps(UI0))
def app(r):
    u = r.request.url.split('?')[0].replace('https://app.test/', '')
    if u == 'index.html': return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
    f = os.path.join(root, u)
    if os.path.isfile(f): return r.fulfill(status=200, body=open(f, 'rb').read())
    return r.fulfill(status=404, body=b'')
# where the Master sits with the channels scrolled to the start: pinned = its right edge at the Mixer's right edge
GEO = """(()=>{const w=document.getElementById('mixWin'),ms=w.querySelector('.mxs'),M=ms.querySelector('.mx.master');ms.scrollLeft=0;
 const a=ms.getBoundingClientRect(),m=M.getBoundingClientRect();return {off:Math.round(m.right-a.right),pos:getComputedStyle(M).position,btn:!!w.querySelector('.mxpin.on'),unpin:w.classList.contains('mxunpin')}})()"""
SEL = """(k=>{const m=[...document.querySelectorAll('#mixWin .mxs>.mx[data-id]')];document.querySelectorAll('#mixWin .mx.sel').forEach(e=>e.classList.remove('sel'));
 const L=k==='master'?document.querySelector('#mixWin .mx.master'):m.filter(e=>!e.classList.contains('master')).pop();L.classList.add('sel')})"""
with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"], executable_path=os.environ.get('CHROME') or None)
    pg = b.new_context(viewport={'width': 1600, 'height': 1000}).new_page()
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e))); pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(app))
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1500)
    R = lambda e: pg.evaluate("e=>AudioLab.run(e)", e)
    R("openDemoFractals()"); pg.wait_for_timeout(2500); R("openMixer()"); pg.wait_for_timeout(2000)
    R("(()=>{UI.mxCapW=700;mxAutoW();mxFit()})()"); pg.wait_for_timeout(1000)
    g = R(GEO); ok(g['btn'] and abs(g['off']) <= 1, 'pinned Master in view', g)
    for k in ('last', 'master'):
        R(SEL + "('%s')" % k); pg.wait_for_timeout(300)
        g = R(GEO); ok(g['btn'] and g['pos'] == 'sticky' and abs(g['off']) <= 1, 'pinned Master in view with the %s strip selected' % k, g)
    pg.click('#mixWin .mxpin'); pg.wait_for_timeout(300); g = R(GEO)
    ok(g['unpin'] and g['off'] > 200, 'unpinned Master scrolls with the channels', g)
    pg.click('#mixWin .mxpin'); pg.wait_for_timeout(300); g = R(GEO)
    ok(not g['unpin'] and abs(g['off']) <= 1, 'pinned again: in view', g)
    # grabbing the empty top of the channels (where the group bridge is) must not move the window
    r0 = pg.evaluate("()=>{const w=document.getElementById('mixWin');return [w.offsetLeft,w.offsetTop]}")
    xy = pg.evaluate("()=>{const ms=document.querySelector('#mixWin .mxs'),r=ms.getBoundingClientRect();for(let x=r.left+20;x<r.right-200;x+=7)for(let y=r.top+2;y<r.top+40;y+=2)if(document.elementFromPoint(x,y)===ms)return [x,y];return null}")
    ok(xy is not None, 'found an empty spot at the top of the channels', xy)
    pg.mouse.move(*xy); pg.mouse.down(); pg.mouse.move(xy[0] + 80, xy[1] + 60, steps=6); pg.mouse.up(); pg.wait_for_timeout(300)
    r1 = pg.evaluate("()=>{const w=document.getElementById('mixWin');return [w.offsetLeft,w.offsetTop]}")
    ok(r0 == r1, 'dragging the empty top of the channels does not move the Mixer', [r0, r1])
    ok(not errs, 'no page errors', errs)
    b.close()
print('task MPF: ' + ('all ok' if not FAIL else 'FAILED')); sys.exit(1 if FAIL else 0)
