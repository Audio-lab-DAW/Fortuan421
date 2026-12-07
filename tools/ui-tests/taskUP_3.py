#!/usr/bin/env python3
# for: task UP
"""Task UP3 (lane U; UP22 adds the compact Throw button, polish pass area 3): the mixer at 2194x1139 at 1.75x, dark and Light, normal and compact.
   Pins: the pinned Master strip is flush with the mixer's right edge (no strip shows to its right); instrument slot names end in an
   ellipsis (block line, not a flex box); "Sends" and the fader scale reach AA; no other text in the strips under AA (dropdown arrows and the disabled guard reset aside).
   python3 tools/ui-tests/taskUP_3.py [index.html] [out dir]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
CON = open(os.path.join(H, '../feature-lab/up/up_contrast.js'), encoding='utf-8').read().split('*/', 1)[1]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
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
    ok(R("!!document.getElementById('upCss3')"), 'the UP3 block is in')
    pg.evaluate("()=>document.getElementById('mBtn').click()"); pg.wait_for_timeout(800)
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        for cmp in (0, 1):
            R("UI.mxCompact=%s;(()=>{const w=document.getElementById('mixWin');w.classList.toggle('mxcmp',!!UI.mxCompact);try{mxFit()}catch(e){};renderMixer()})()" % ('true' if cmp else 'false')); pg.wait_for_timeout(500)
            tag = '%s %s' % (m, 'compact' if cmp else 'normal')
            g = R("(()=>{const w=document.getElementById('mixWin'),ms=w.querySelector('.mxs'),mr=w.querySelector('.mx.master').getBoundingClientRect(),r=ms.getBoundingClientRect();return[r.right-(ms.offsetWidth-ms.clientWidth),mr.right]})()")
            # live fix (v0.847): compact channels have their own pin, off by default; an unpinned master scrolls with the channels
            if R("document.getElementById('mixWin').classList.contains('mxunpin')"):
                ok(R("getComputedStyle(document.querySelector('#mixWin .mx.master')).position") == 'relative', tag + ': the unpinned Master strip scrolls with the channels', g)
                # for: task API-UP23: scrolled to the end, only the end padding and the cable layer's edge (<= 16 px) follow the unpinned master
                if R("!!document.getElementById('upCss23')"):
                    R("(()=>{const ms=document.querySelector('#mixWin .mxs');ms.scrollLeft=ms.scrollWidth})()"); pg.wait_for_timeout(300)
                    e = R("(()=>{const ms=document.querySelector('#mixWin .mxs');return ms.scrollWidth-(ms.querySelector('.mx.master').offsetLeft+ms.querySelector('.mx.master').offsetWidth)})()")
                    ok(e <= 16, tag + ': no empty gap after the unpinned Master at the end of the scroll (UP23)', e)
            else:
                ok(abs(g[0] - g[1]) <= 1.5, tag + ': the Master strip is flush with the right edge', g)
            th = R("(()=>{const w=document.getElementById('mixWin');return w.classList.contains('mxcmp')?[...w.querySelectorAll('.ftth')].map(b=>[b.scrollWidth,b.clientWidth]):[]})()")
            ok(all(x[0] <= x[1] for x in th), tag + ': the return strip\'s Throw button fits its compact strip (UP22)', th)
            i = R("(()=>{const e=document.querySelector('#mixWin .slot.inst');const cs=getComputedStyle(e);return[cs.display,cs.textOverflow,cs.whiteSpace,cs.overflow]})()")
            ok(i == ['block', 'ellipsis', 'nowrap', 'hidden'], tag + ': instrument slot names end in an ellipsis', i)
            bad = [r for r in pg.evaluate(CON, '#mixWin .mx') if r[0] not in ('▾', '↺') and r[6] != 'CLIP']
            ok(not bad, tag + ': strip text AA', bad[:4])
            bb = pg.evaluate("()=>{const r=document.getElementById('mixWin').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
            pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up3_mix_%s_%d.png' % (m, cmp)), clip={'x': max(0, bb[0]), 'y': max(0, bb[1]), 'width': min(bb[2], 2194), 'height': bb[3]})
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
