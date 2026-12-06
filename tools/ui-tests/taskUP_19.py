#!/usr/bin/env python3
# for: task UP
"""Task UP19 (lane U, polish pass round 3, area 3: the mixer): the master's Mono / Dim / L<->R / Loss labels are whole and the
   buttons do not overlap or leave the strip; two-word output names (Kick & Bass) fit the output picker; the cable legend toggles
   are AA. 2194x1139 at 1.75x, dark and Light.
   python3 tools/ui-tests/taskUP_19.py [index.html] [out dir]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
MON = """(()=>{const m=document.querySelector('#mixWin .mx.master'),M=m.getBoundingClientRect();const B=[...m.querySelectorAll('.mxmon button')].map(b=>{const q=b.getBoundingClientRect();return[b.textContent,q.left,q.right,b.scrollWidth-b.clientWidth]});
 let ov=0;for(let i=1;i<B.length;i++)if(B[i][1]<B[i-1][2]-.5)ov++;return{n:B.length,ov,out:B.filter(b=>b[1]<M.left-.5||b[2]>M.right+.5).length,cut:B.filter(b=>b[3]>0).map(b=>b[0])}})()"""
OUTS = """(()=>[...document.querySelectorAll('#mixWin .mxout span')].filter(e=>e.textContent.length<=11).map(e=>[e.textContent,e.scrollWidth-e.clientWidth]).filter(x=>x[1]>0))()"""
CL = """(()=>[...document.querySelectorAll('#mixWin .cablg .cl2:not(.on)')].map(e=>[e.textContent.trim(),+getComputedStyle(e).opacity]))()"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss19')"), 'the UP19 block is in')
    pg.evaluate("()=>document.getElementById('mBtn').click()"); pg.wait_for_timeout(1200)
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        d = R(MON); ok(d['n'] == 4, m + ': four monitor buttons on the master', d)
        ok(not d['cut'], m + ': Mono / Dim / L<->R / Loss labels are whole', d['cut'])
        ok(d['ov'] == 0 and d['out'] == 0, m + ': they do not overlap and stay inside the master strip', d)
        o = R(OUTS); ok(not o, m + ': output names up to 11 characters (Kick & Bass) are not cut', o)
        c = R(CL); ok(c and all(x[1] >= .8 for x in c), m + ': cable legend toggles AA (opacity >= .8)', c)
    bb = pg.evaluate("()=>{const r=document.getElementById('mixWin').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
    pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up19_mixer.png'), clip={'x': bb[0], 'y': bb[1], 'width': min(bb[2], 2194 - bb[0]), 'height': min(bb[3], 1139 - bb[1])})
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
