#!/usr/bin/env python3
# for: task UP
"""Task UP18 (lane U, polish pass round 3, area 2): a return track shows its name (the RETURN badge took the whole box), cut names
   get the full name as tooltip, and keyboard focus below the visible headers keeps headers and lanes together. 2194x1139 at 1.75x.
   python3 tools/ui-tests/taskUP_18.py [index.html] [out dir]"""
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
_RD = """(()=>[...document.querySelectorAll('#hdrin .hdr')].slice(0,8).flatMap(h=>[...h.querySelectorAll('.hpd output,.kn output')].filter(e=>e.getBoundingClientRect().width>0).map(e=>[h.classList.contains('sel'),getComputedStyle(e).color,getComputedStyle(h.querySelector('.nm')).color])))()"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss18')"), 'the UP18 block is in')
    for mode in ('dark', 'light'):
        if mode == 'light': R(LIGHT); pg.wait_for_timeout(700)
        for th in (46, 70, 114):
            R("V.th=%d;renderHeaders();drawArr()" % th); pg.wait_for_timeout(300)
            d = R("[...document.querySelectorAll('#hdrin .hdr.kret .nm')].map(n=>[n.textContent,getComputedStyle(n,'::before').content,n.getBoundingClientRect().width])")
            ok(d and all(c in ('none', 'normal') for t, c, w in d), '%s %d px: return tracks show no badge inside the name' % (mode, th), d)
    R("V.th=70;V.y=0;clampV();renderHeaders();drawArr()"); pg.wait_for_timeout(400)
    n = pg.query_selector_all('#hdrin .hdr .nm')
    cut = [x for x in n if x.evaluate("n=>n.scrollWidth>n.clientWidth+1")]
    if cut:
        cut[0].evaluate("n=>n.dispatchEvent(new PointerEvent('pointerover',{bubbles:true}))")
        t = cut[0].evaluate("n=>[n.textContent.trim(),n.title]")
        ok(t[1].startswith(t[0]) or t[1].startswith('Return track: ' + t[0]), 'a cut name gets its full name as tooltip', t)
    y0 = R("V.y")
    R("(()=>{const h=[...document.querySelectorAll('#hdrin .hdr')].pop();h.querySelector('button').focus()})()"); pg.wait_for_timeout(500)
    st = R("[document.getElementById('hdrclip').scrollTop,V.y]")
    for _ in range(10):   # (API 7 Dec) the scroll event comes with a frame: on a slow runner later than 500 ms
        if st[0] == 0 and st[1] > y0: break
        pg.wait_for_timeout(300); st = R("[document.getElementById('hdrclip').scrollTop,V.y]")
    ok(st[0] == 0 and st[1] > y0, 'focus below the rows scrolls the arrangement, not the header column', [y0, st])
    al = R("(()=>{const i=S.tracks.length-1,h=[...document.querySelectorAll('#hdrin .hdr')].pop().getBoundingClientRect(),c=document.getElementById('hdrclip').getBoundingClientRect();return [h.top,h.bottom,c.top,c.bottom]})()")
    ok(al[1] > al[2] and al[0] < al[3], 'the focused header is in view', al)
    pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up18_focus.png'), clip={'x': 0, 'y': 0, 'width': 1100, 'height': 1139})
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
