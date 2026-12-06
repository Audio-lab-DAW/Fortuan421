#!/usr/bin/env python3
# for: task UP
"""Task UP11 (lane U, polish pass round 2, area 3: the mixer): the master's Fit to headroom / VCA / Snapshots / Routing row is a
   compact styled row from the start (not four plain stacked buttons until Fit to headroom was opened once), its buttons do not
   overlap and stay inside the strip; the LUFS and Peak numbers never shrink under their units while playing. 2194x1139 at 1.75x.
   python3 tools/ui-tests/taskUP_11.py [index.html] [out dir]"""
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
ROW = """(()=>{const m=document.querySelector('#mixWin .mx.master'),r=m.querySelector(':scope>.fhrow'),M=m.getBoundingClientRect();if(!r)return null;
 const B=[...r.querySelectorAll('button')].map(b=>{const q=b.getBoundingClientRect();return[b.textContent,q.left,q.top,q.right,q.bottom,b.scrollWidth>b.clientWidth+1]});
 let ov=0;for(let i=0;i<B.length;i++)for(let j=i+1;j<B.length;j++){const a=B[i],c=B[j];if(a[1]<c[3]-.5&&c[1]<a[3]-.5&&a[2]<c[4]-.5&&c[2]<a[4]-.5)ov++}
 return{n:B.length,h:Math.max(...B.map(b=>b[4]-b[2])),rows:new Set(B.map(b=>Math.round(b[2]))).size,ov,out:B.filter(b=>b[1]<M.left-.5||b[3]>M.right+.5).length,cut:B.filter(b=>b[5]).map(b=>b[0])}})()"""
LU = """(()=>[...document.querySelectorAll('#mixWin .mxlu b,#mixWin .mxlu small')].map(e=>[e.textContent,e.scrollWidth-e.clientWidth]).concat([[ 'pair',(()=>{const b=document.getElementById('mxLu'),s=b.nextElementSibling;return s.getBoundingClientRect().left-b.getBoundingClientRect().right})()],['pk',(()=>{const b=document.getElementById('mxPk'),s=b.nextElementSibling;return s.getBoundingClientRect().left-b.getBoundingClientRect().right})()]]))()"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss11')"), 'the UP11 block is in')
    pg.evaluate("()=>document.getElementById('mBtn').click()"); pg.wait_for_timeout(900)
    ok(not R("!!document.getElementById('fhCss')"), 'Fit to headroom window not opened yet (its CSS is absent)')
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        d = R(ROW); ok(d and d['n'] >= 1, m + ': the master button row is there', d)
        if d:
            ok(d['h'] <= 22, m + ': its buttons are compact (not the 26 px default)', d['h'])
            ok(d['ov'] == 0 and d['out'] == 0, m + ': the buttons do not overlap and stay inside the master strip', d)
            ok(not d['cut'], m + ': no button label is cut', d['cut'])
            ok(d['rows'] <= 3, m + ': at most three lines', d['rows'])
    R("start()"); pg.wait_for_timeout(2500)
    l = R(LU); ok(all(x[1] <= 1 for x in l[:-2]), 'playing: LUFS/Peak numbers and units are not squeezed', l)
    ok(l[-2][1] >= 1 and l[-1][1] >= 1, 'playing: a gap between each number and its unit', l[-2:])
    R("stop()")
    bb = pg.evaluate("()=>{const r=document.querySelector('#mixWin .mx.master').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
    pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up11_master.png'), clip={'x': bb[0], 'y': bb[1], 'width': bb[2], 'height': bb[3]})
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
