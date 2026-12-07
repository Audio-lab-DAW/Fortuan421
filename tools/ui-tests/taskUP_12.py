#!/usr/bin/env python3
# for: task UP
"""Task UP12 (lane U, polish pass round 2, area 4: devices): knob and fader names inside a device never run into their neighbour
   (at least 2.5 px of air between two names on one line: Bounce, Square bass, Sing Synth, Growl, Compressor, Analog), the 8-column
   knob grid stays inside its panel, and a preset name cut by the frame's preset box shows in full in its tooltip. 2194x1139 at 1.75x.
   python3 tools/ui-tests/taskUP_12.py [index.html] [out dir]"""
import sys, os, json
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
TOUCH = """()=>{const L=[];for(const e of document.querySelectorAll('#fxin .kn>span,#fxin .vb .vl')){const r=document.createRange();r.selectNodeContents(e);const q=r.getBoundingClientRect();if(q.width<2)continue;L.push([e.textContent.trim(),q.left,q.top,q.right,q.bottom])}
 const o=[];for(const a of L)for(const b of L){if(a===b)continue;const vo=Math.min(a[4],b[4])-Math.max(a[2],b[2]);if(vo<(a[4]-a[2])*.5)continue;const g=b[1]-a[3];if(a[1]<b[1]&&g<2.5&&g>-60)o.push([a[0],b[0],+g.toFixed(1)])}return o}"""
GRID = """()=>[...document.querySelectorAll('#fxin .emk')].map(g=>{const P=g.closest('.dfc,.dfs,.devb');const k=g.lastElementChild;return P&&k?Math.round(P.getBoundingClientRect().right-k.getBoundingClientRect().right):99})"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss12')"), 'the UP12 block is in')
    CASES = [('in', 'bball'), ('in', 'sbass'), ('in', 'vxsyn'), ('in', 'growl'), ('in', 'bass'), ('fx', 'comp'), ('fx', 'blur'), ('fx', 'limit')]
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        for kind, v in CASES:
            if kind == 'fx': R("(()=>{const t=S.tracks[1];t.fx=[mkFx(%s)];selT=t.id;changed(true);renderFx();return 1})()" % json.dumps(v))
            else: R("(()=>{const t=S.tracks[1];const I=t.inst;for(const q of Object.keys(I))delete I[q];Object.assign(I,JSON.parse(JSON.stringify(PRESETS[%s])),{preset:%s});t.fx=[];selT=t.id;changed(true);renderFx();return 1})()" % (json.dumps(v), json.dumps(v)))
            pg.wait_for_timeout(400); tag = m + ' ' + v
            t = pg.evaluate(TOUCH); ok(not t, tag + ': knob and fader names have air between them', t[:4])
            g = pg.evaluate(GRID); ok(all(x >= 0 for x in g), tag + ': the knob grid stays inside its panel', g)
            if kind == 'fx' and v in ('blur', 'limit'):
                d = pg.evaluate("""()=>{const s=[...document.querySelectorAll('#fxin .dupre select')].pop();if(!s)return null;const r=s.getBoundingClientRect();
                   s.dispatchEvent(new PointerEvent('pointerover',{bubbles:true,clientX:r.x+5,clientY:r.y+5}));
                   const c=document.createElement('canvas').getContext('2d'),cs=getComputedStyle(s);c.font=cs.fontWeight+' '+cs.fontSize+' '+cs.fontFamily;const n=s.options[s.selectedIndex].text.trim();
                   const cut=c.measureText(n).width>s.clientWidth-parseFloat(cs.paddingLeft)-parseFloat(cs.paddingRight)-14;return[n,s.title,cut]}""")
                # API (6 Dec): a name that fits gets no tooltip (the glass buttons' fonts made 'Soft smear' fit); only a cut name must be named
                ok(d and (d[1].startswith(d[0]) if d[2] else not d[1].startswith(d[0] + '\n')), tag + ': the preset box tooltip names the whole preset when it is cut', d)
            if v == 'comp':  # UP25 (API, 7 Dec): the track column's A/B box keeps its 'A→B' button whole
                c = pg.evaluate("()=>{const a=document.querySelector('#fxin .tdab'),c=a&&a.querySelector('.abc');if(!c)return null;return[Math.round(a.getBoundingClientRect().bottom-c.getBoundingClientRect().bottom),getComputedStyle(a).flexShrink]}")
                ok(c is None or c[0] >= 0, tag + ': the A/B box shows its copy button whole', c)
            if m == 'dark' and v in ('bball', 'comp'):
                bb = pg.evaluate("()=>{const r=document.getElementById('fx').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
                pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up12_%s.png' % v), clip={'x': 0, 'y': bb[1], 'width': 2194, 'height': bb[3]})
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
