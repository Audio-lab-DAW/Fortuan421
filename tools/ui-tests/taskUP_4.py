#!/usr/bin/env python3
# for: task UP
"""Task UP4 (lane U, polish pass area 4): devices at 2194x1139 at 1.75x, dark and Light.
   Pins: on a set of effects and instruments (Kick designer, Pro EQ, Compressor, Drum kit, Sampler, Sing Synth, Mouth Kit, Emitter,
   Square bass) no text inside #fxin is under AA or cut off (dropdown arrows, the pads' hidden mute letter and switched-off EQ band chips
   aside); "Bass mono" fits whole in the channel strip; the Sampler's mode buttons stay on one line.
   python3 tools/ui-tests/taskUP_4.py [index.html] [out dir]"""
import sys, os, json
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
    ok(R("!!document.getElementById('upCss4')"), 'the UP4 block is in')
    CASES = [('fx', ['eq', 'comp', 'delay']), ('in', 'kick'), ('in', 'drums'), ('in', 'sampler'), ('in', 'vxsyn'), ('in', 'vxkit'), ('in', 'emit'), ('in', 'sbass')]
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        for kind, v in CASES:
            if kind == 'fx': R("(()=>{const t=S.tracks[1];t.fx=%s.map(k=>mkFx(k));selT=t.id;changed(true);renderFx();return 1})()" % json.dumps(v)); tag = '+'.join(v)
            else: R("(()=>{const t=S.tracks[1];const I=t.inst;for(const q of Object.keys(I))delete I[q];Object.assign(I,JSON.parse(JSON.stringify(PRESETS[%s])),{preset:%s});t.fx=[];selT=t.id;changed(true);renderFx();return 1})()" % (json.dumps(v), json.dumps(v))); tag = v
            pg.wait_for_timeout(450); tag = m + ' ' + tag
            bad = [r for r in pg.evaluate(CON, '#fxin') if r[0] not in ('\u25be', '\u21ba') and r[1] != 'pm' and r[7] < 2194]
            bad = [r for r in bad if not pg.evaluate("([x,y])=>{const e=document.elementFromPoint(x+2,y+2);return !!(e&&e.closest('.eqc.off'))}", [r[7], r[8]])]
            ok(not bad, tag + ': device text AA and not cut off', bad[:4])
            if v == 'kick':
                g = R("(()=>{const e=document.querySelector('#fxin .tdev2 .mxbm>span');return[e.scrollWidth,e.clientWidth]})()")
                ok(g[0] <= g[1], tag + ': Bass mono fits whole', g)
            if v == 'sampler':
                h = R("[...document.querySelectorAll('#fxin .seg.smode button')].map(e=>Math.round(e.getBoundingClientRect().height))")
                ok(h and max(h) <= 24, tag + ': Sampler mode buttons on one line', h)
            bb = pg.evaluate("()=>{const r=document.getElementById('fx').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
            pg.screenshot(path=os.path.join(OUT, 'up4_%s.png' % tag.replace(' ', '_')), clip={'x': 0, 'y': bb[1], 'width': 2194, 'height': bb[3]}, timeout=240000)  # API-79: slow runners take over 30 s for this shot
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
