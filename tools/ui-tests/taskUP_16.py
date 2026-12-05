#!/usr/bin/env python3
# for: task UP
"""Task UP16 (lane U, polish pass round 2, area 8): the rack device at 2194x1139 at 1.75x, dark and Light.
   Pins: the chosen chain's Pan chip does not sit on the bar's centre line; knob rows in the rack's device cards keep 5 px or more
   between a value and the next row's name; no enabled text in the rack under AA (Light: lit buttons too) or cut off (chain names have tooltips); no page errors.
   python3 tools/ui-tests/taskUP_16.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
CON = open(os.path.join(H, '../feature-lab/up/up_contrast.js'), encoding='utf-8').read().split('*/', 1)[1]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
RACK = "(()=>{const t=S.tracks.find(t=>t.kind!=='master'&&Array.isArray(t.fx)&&t.fx.length);selectTrack(t.id);ftF33Wrap(t);const r=curT().fx.find(q=>q.type===FTR33.TYPE);r.p.ch.push(ftF33Chain('Parallel crush with a long name'));ftF33Done(false);return 1})()"
PAN = "(()=>{const h=document.querySelector('.ftrk-st .hb.pan');if(!h)return null;const o=h.querySelector('output').getBoundingClientRect(),z=h.querySelector('.hz').getBoundingClientRect();return [Math.round(o.left),Math.round(o.right),Math.round(z.left)]})()"
GAP = "(()=>{let m=99;for(const k of document.querySelectorAll('.ftrk-kn')){const c=[...k.children];for(const a of c)for(const b of c){const ao=a.querySelector('output'),bs=b.querySelector('span');if(!ao||!bs)continue;const A=ao.getBoundingClientRect(),B=bs.getBoundingClientRect();if(B.top>A.top&&Math.abs(A.left-B.left)<40)m=Math.min(m,B.top-A.bottom)}}return Math.round(m)})()"
CUT = lambda bad: [x for x in bad if 'Parallel crush' not in x[0] and x[0] not in ('Move in', '‹', '›')]  # a cut chain name has its tooltip (UP8); Move in and the move arrows are disabled here
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss16')"), 'the UP16 block is in')
    R(RACK); pg.wait_for_timeout(1200)
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(900)
        r = R(PAN)
        ok(r and not (r[0] <= r[2] <= r[1]), m + ': rack Pan chip off the centre line', r)
        g = R(GAP)
        ok(g >= 5, m + ': rack knob rows keep room between a value and the next name', g)
        bad = CUT(pg.evaluate(CON, '.ftrk'))
        ok(not bad, m + ': rack: text AA, not cut off', bad[:4])
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
