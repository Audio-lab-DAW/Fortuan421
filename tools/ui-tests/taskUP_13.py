#!/usr/bin/env python3
# for: task UP
"""Task UP13 (lane U, polish pass round 2, area 5) at 2194x1139 at 1.75x, dark and Light.
   Pins: the piano roll's lane picker (#prLane) sits in the tool bar, above the note grid, and covers no part of the velocity lane;
   in Light the take lane headers' text reads at AA against the pixels behind it (median of the header's screenshot) and the
   header's lanes button when on is a dark chip with its yellow at AA; no page errors.
   python3 tools/ui-tests/taskUP_13.py [index.html] [out dir]"""
import sys, os, io, statistics
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
from PIL import Image
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
def lum(c):
    f = lambda v: (v / 255) / 12.92 if v / 255 <= .03928 else (((v / 255) + .055) / 1.055) ** 2.4
    return .2126 * f(c[0]) + .7152 * f(c[1]) + .0722 * f(c[2])
def cr(a, b):
    x, y = lum(a), lum(b); return (max(x, y) + .05) / (min(x, y) + .05)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss13')"), 'the UP13 block is in')
    R("(()=>{const t=mkTrack('audio',null,'Vocal takes');S.tracks.unshift(t);const b=ctx.createBuffer(1,Math.round(44100*60/120*13),44100),id=addBuf(b);const C=mkClip({start:0,len:4,off:5,buf:id,dur:b.duration,name:'Vocal take'});t.clips.push(C);C.ltLoop={a:0,L:4,o:1,n:3};LT_HOOKS.takeLanes(t,C);t.lanesOn=1;renderHeaders();dirty=true;return 1})()")
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(900)
        R("(()=>{closePR();const t=S.tracks.find(t=>t.clips.some(c=>c.notes&&c.notes.length>3));openPR(t,t.clips.find(c=>c.notes&&c.notes.length>3));return 1})()"); pg.wait_for_timeout(800)
        g = R("(()=>{const s=document.getElementById('prLane'),c=prc.getBoundingClientRect(),r=s.getBoundingClientRect(),bar=document.querySelector('#pr .prbar');return[!!s.closest('.prbar'),Math.round(r.bottom),Math.round(c.top),r.width>40&&r.height>12,getComputedStyle(s).display!=='none',s.value]})()")
        ok(g[0] and g[1] <= g[2] and g[3] and g[4] and g[5] == 'vel', m + ': the lane picker sits in the tool bar, above the grid and the velocity lane', g)
        pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up13_%s_pr.png' % m)); R("closePR()"); pg.wait_for_timeout(500)
        hs = pg.query_selector_all('#hdrin .lhd')
        ok(len(hs) >= 4, m + ': the take lane headers are shown', len(hs))
        worst = 99
        for h in hs[:3]:
            fg = pg.evaluate("e=>{const c=getComputedStyle(e.querySelector('b')||e).color.match(/\\d+/g).map(Number);return c}", h)
            im = Image.open(io.BytesIO(h.screenshot(timeout=240000, animations='disabled'))).convert('RGB'); px = list(im.getdata())
            bg = tuple(statistics.median(c[i] for c in px) for i in range(3))
            worst = min(worst, cr(fg, bg))
        ok(worst >= 4.5, m + ': take lane header text AA on the pixels behind it', round(worst, 2))
        on = pg.query_selector('#hdrin .hdr .lnb.on')
        if on:
            c = pg.evaluate("e=>{const s=getComputedStyle(e);return[s.color.match(/\\d+/g).map(Number),s.backgroundColor.match(/[\\d.]+/g).map(Number)]}", on)
            ok(len(c[1]) == 3 or c[1][3] > .9 if m == 'light' else True, m + ': the lanes button when on is an opaque chip in Light', c)
            if m == 'light': ok(cr(c[0], c[1][:3]) >= 4.5, m + ': its yellow on the chip at AA', round(cr(c[0], c[1][:3]), 2))
        else: ok(False, m + ': the lanes button is on')
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
