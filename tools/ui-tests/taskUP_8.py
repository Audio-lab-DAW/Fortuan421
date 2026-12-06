#!/usr/bin/env python3
# for: task UP
"""Task UP8 (lane U, polish pass area 8): the Mastering page, the export windows and racks at 2194x1139 at 1.75x, dark and Light.
   Pins: the export page's preset row stays on one line; the format cards keep 10 px or more over the labels under them; the export
   progress pill stays inside the tab bar and the status line is hidden while it shows; the Mastering page's number heads line up
   with their numbers (right edges within 2 px); a cut rack chain name has the whole name in its tooltip; no enabled text under AA
   or cut off on the Mastering page, the album export menu and the export page; no page errors.
   python3 tools/ui-tests/taskUP_8.py [index.html] [out dir]"""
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
SONGS = "(()=>{const mk=f=>{const n=44100*6,b=new AudioBuffer({length:n,sampleRate:44100,numberOfChannels:2});for(let c=0;c<2;c++){const d=b.getChannelData(c);for(let i=0;i<n;i++)d[i]=.3*Math.sin(i*f)}return b};if(!ftF28Items().length){ftF28AddBuf(mk(.03),'Opening track with a fairly long name','file');ftF28AddBuf(mk(.05),'Second song','file')}ftF28Open();return 1})()"
DISARR = lambda bad: [x for x in bad if x[0] not in ('↑', '↓')]  # the first row's up and the last row's down arrow are disabled
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss8')"), 'the UP8 block is in')
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        R(SONGS); pg.wait_for_timeout(1200)
        ok(not DISARR(pg.evaluate(CON, '.ft28')), m + ': Mastering page: text AA, not cut off', DISARR(pg.evaluate(CON, '.ft28'))[:4])
        d = R("(()=>{const h=[...FT28.el.querySelectorAll('.ft28hd>span')].slice(1,4).map(e=>{const r=document.createRange();r.selectNodeContents(e);return r.getBoundingClientRect().right});const v=[...FT28.el.querySelectorAll('.ft28l span.v')].slice(0,3).map(e=>{const r=document.createRange();r.selectNodeContents(e);return r.getBoundingClientRect().right});return h.map((x,i)=>Math.round(Math.abs(x-v[i])))})()")
        ok(len(d) == 3 and max(d) <= 2, m + ': Starts, Length and Loudness heads end over their numbers', d)
        pg.screenshot(path=os.path.join(OUT, 'up8_%s_mastering.png' % m), timeout=240000, animations='disabled', scale='css')
        R("(()=>{const b=FT28.el.querySelector('[data-a=\"export\"]'),r=b.getBoundingClientRect(),z=ZOOM||1;ftF28bMenu(r.left/z,r.bottom/z+2);return 1})()"); pg.wait_for_timeout(500)
        ok(not pg.evaluate(CON, '#ctxm'), m + ': album export menu: text AA, not cut off', pg.evaluate(CON, '#ctxm')[:4])
        pg.keyboard.press('Escape'); R("try{closeMenu()}catch(e){}"); R("ftF28Close()"); pg.wait_for_timeout(300)
        R("openSettings('export')"); pg.wait_for_timeout(1000)
        ys = R("[...document.querySelectorAll('.row.exps>*')].map(e=>Math.round(e.getBoundingClientRect().top))")
        ok(len(ys) == 3 and max(ys) - min(ys) <= 2, m + ': export preset row on one line', ys)
        g = R("(()=>{const c=document.getElementById('exFmt').getBoundingClientRect(),n=document.getElementById('exFmt').nextElementSibling;return Math.round(n.getBoundingClientRect().top-c.bottom)})()")
        ok(g >= 10, m + ': room under the format cards', g)
        bad = pg.evaluate(CON, 'section[data-page=export]')
        ok(not bad, m + ': export page: text AA, not cut off', bad[:4])
        vis0 = R("(()=>{const e=document.getElementById('exTop');if(e)e.hidden=true;return getComputedStyle(document.getElementById('dsStat')).visibility})()")
        R("exProg(.42,'Rendering the mix…')"); pg.wait_for_timeout(500)
        r = R("(()=>{const e=document.getElementById('exTop').getBoundingClientRect(),t=document.getElementById('ptabs').getBoundingClientRect();return [Math.round(e.top),Math.round(e.bottom),Math.round(t.bottom),getComputedStyle(document.getElementById('dsStat')).visibility]})()")
        ok(r[0] >= 0 and r[1] <= r[2] and r[3] == 'hidden', m + ': export pill inside the tab bar, status line hidden under it', r)
        pg.screenshot(path=os.path.join(OUT, 'up8_%s_export.png' % m), timeout=240000, animations='disabled', scale='css')
        R("(()=>{exProg(1,'Done');document.getElementById('exTop').hidden=true;return 1})()"); pg.wait_for_timeout(200)
        v1 = R("getComputedStyle(document.getElementById('dsStat')).visibility")
        ok(v1 == vis0, m + ': status line back after the pill (as before it)', [vis0, v1])
        pg.keyboard.press('Escape'); pg.wait_for_timeout(300)
    # racks: a long chain name keeps its whole name in the tooltip
    R("(()=>{const t=S.tracks.find(t=>t.kind!=='master'&&Array.isArray(t.fx)&&t.fx.length);selectTrack(t.id);ftF33Wrap(t);const r=curT().fx.find(q=>q.type===FTR33.TYPE);r.p.ch.push(ftF33Chain('Parallel crush with a long name'));ftF33Done(false);return 1})()"); pg.wait_for_timeout(1200)
    tip = R("(()=>{const b=[...document.querySelectorAll('.ftrk-ch b[data-f33=ren]')].find(e=>e.textContent.startsWith('Parallel'));if(!b)return null;b.dispatchEvent(new PointerEvent('pointerover',{bubbles:true}));return [b.scrollWidth>b.clientWidth,b.title]})()")
    ok(tip and (not tip[0] or tip[1].startswith('Parallel crush with a long name')), 'rack: a cut chain name shows whole in its tooltip', tip)
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
