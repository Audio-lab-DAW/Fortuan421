#!/usr/bin/env python3
# for: task UP
"""Task UP6 (lane U, polish pass area 6): Settings, every tab, and the Assistant's settings at 2194x1139 at 1.75x, dark and Light.
   Pins: no enabled text in any Settings tab under AA or cut off (the theme cards' little previews aside); the Output and Input device
   menus and the loudness targets show their whole choice; the About row's buttons stay on one line; the Quick routes and the Assistant's
   Touch ID boxes sit beside their sentence; no page errors.
   python3 tools/ui-tests/taskUP_6.py [index.html] [out dir]"""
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
M = "(ids=>ids.map(i=>{const e=document.getElementById(i);if(!e||!e.offsetParent)return[i,1];const cs=getComputedStyle(e),c=document.createElement('canvas').getContext('2d');c.font=cs.fontWeight+' '+cs.fontSize+' '+cs.fontFamily;const t=c.measureText(e.options[e.selectedIndex].text).width;return[i,Math.round(e.clientWidth-parseFloat(cs.paddingLeft)-parseFloat(cs.paddingRight)-14-t)]}))"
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
    ok(R("!!document.getElementById('upCss6')"), 'the UP6 block is in')
    tabs = R("(()=>{openSettings();return [...document.querySelectorAll('#setNav [data-tab]')].map(b=>b.dataset.tab)})()")
    ok(len(tabs) >= 12, 'Settings has its tabs', tabs)
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        bad = []
        for t in tabs:
            R("openSettings('%s')" % t); pg.wait_for_timeout(1300)  # API: the change marks refresh once a second; the reset button fades in
            DIS = R("[...document.querySelectorAll('#set :disabled')].map(b=>b.textContent.trim())")
            bad += [[t] + x for x in pg.evaluate(CON, '#set') if x[0] not in DIS and x[1] != 'nm']
        ok(not bad, m + ': every Settings tab: text AA, not cut off', bad[:5])
        R("openSettings('audio')"); pg.wait_for_timeout(300)
        s = R(M + "(['outSel','ifdIn'])")
        ok(all(w >= 0 for _, w in s), m + ': device menus show "System default" whole', s)
        R("openSettings('files')"); pg.wait_for_timeout(300)
        s = R(M + "(['st8Lufs','st8NLufs'])")
        ok(all(w >= 0 for _, w in s), m + ': loudness target menus show "(−14 LUFS)" whole', s)
        R("openSettings('general')"); pg.wait_for_timeout(300)
        a = R("[...document.querySelectorAll('#set .aboutrow button')].map(b=>Math.round(b.getBoundingClientRect().height))")
        ok(a and max(a) <= 32, m + ': About buttons on one line', a)
        q = R("(()=>{const l=document.querySelector('#st16Rt label.chk');if(!l)return[0,0];const i=l.querySelector('input').getBoundingClientRect(),r=l.getBoundingClientRect();return[Math.round(i.top-r.top),Math.round(i.left-r.left)]})()")
        ok(q[0] <= 6, m + ': Quick routes box on the label\'s first line', q)
        pg.screenshot(path=os.path.join(OUT, "up6_%s_settings.png" % m), timeout=240000, animations="disabled", scale="css"); R("closeSet()")
        R("aiOpen(true)"); pg.wait_for_timeout(300)
        R("(()=>{AS.api={status:async()=>({supported:true,hasKey:true,where:'the Keychain',model:'m',models:[],stopUsd:5,touchId:true,month:{}}),set:async()=>{}};const p=document.querySelector('#aip .asset');p.hidden=false;asSetRender();return 1})()"); pg.wait_for_timeout(400)
        t = R("(()=>{const l=document.querySelector('#aip .ascb');if(!l)return null;const i=l.querySelector('input').getBoundingClientRect(),r=l.getBoundingClientRect();return[Math.round(i.top-r.top),Math.round(r.height)]})()")
        ok(t and t[0] <= 6 and t[1] < 60, m + ': Assistant Touch ID box beside its sentence', t)
        bad = pg.evaluate(CON, '#aip'); ok(not bad, m + ': Assistant settings text AA', bad[:4])
        R("AS.api=null;aiOpen(false)")
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
