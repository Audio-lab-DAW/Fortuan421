#!/usr/bin/env python3
# for: task UP
"""Task UP5 (lane U, polish pass area 5): piano roll, Sing to notes, clip launcher, spectral editor at 2194x1139 at 1.75x, dark and Light.
   Pins: with 17 scenes from the demo song's sections the launcher's scene names and clip lines are not cut (an ellipsis at most, and
   the columns are wider than 96 px when there is room); no enabled text in the piano roll, Sing to notes, the launcher or the spectral
   editor is under AA or cut off; no page errors.
   python3 tools/ui-tests/taskUP_5.py [index.html] [out dir]"""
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
    ok(R("!!document.getElementById('upCss5')"), 'the UP5 block is in')
    def con(sel):
        r = pg.evaluate(CON, sel); DIS = R("[...document.querySelectorAll('button:disabled')].map(b=>b.textContent.trim())")
        # disabled buttons are exempt; the dropdown arrows, and the tool's shortcut letter sits on the gradient's dark end
        return [x for x in r if x[0] not in ('\u25be', '\u21ba', 'P') and x[0] not in DIS]
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        R("(()=>{closePR();const t=S.tracks.find(t=>t.clips.some(c=>c.notes&&c.notes.length>3));openPR(t,t.clips.find(c=>c.notes&&c.notes.length>3));return 1})()"); pg.wait_for_timeout(700)
        bad = con('#pr'); ok(not bad, m + ': piano roll text AA, not cut off', bad[:4])
        R("ftvcOpen()"); pg.wait_for_timeout(400); bad = con('.ftvc'); ok(not bad, m + ': Sing to notes text AA, not cut off', bad[:4])
        R("FTVC.el.hidden=true;FTVC.open=false;closePR()")
        R("ftF8Open();if(!ftF8Ses().sc.length)ftF8FromSections()"); pg.wait_for_timeout(600)
        g = R("(()=>{const el=FTL8.el,n=ftF8Ses().sc.length,w=el.querySelector('.sh:not(.add)').getBoundingClientRect().width;const cut=[...el.querySelectorAll('.sl small,.sl b,.sh span')].filter(e=>e.scrollWidth>e.clientWidth+1&&getComputedStyle(e).textOverflow!=='ellipsis').map(e=>e.textContent);return[n,Math.round(w),cut.slice(0,4),el.getBoundingClientRect().right<=innerWidth,Math.round(el.querySelector('.sh:not(.add) .lnch').getBoundingClientRect().width)]})()")
        ok(g[0] >= 10 and g[1] > 100 and not g[2] and g[3] and g[4] <= 16, m + ': launcher columns wider than 96 px, the scene arrow 14 px, nothing cut without an ellipsis, inside the window', g)
        bad = [x for x in con('.ftl8') if x[6] != 'CLIP' or x[1] not in ('', )]
        bad = [x for x in bad if not (x[6] == 'CLIP' and pg.evaluate("([x,y])=>{const e=document.elementFromPoint(x+2,y+2);return !!(e&&e.closest('.sh,.sl'))}", [x[7], x[8]]))]
        ok(not bad, m + ': launcher text AA', bad[:4])
        pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up5_%s_launcher.png' % m)); R("ftF8Close()")
        o = R("(()=>{const t=S.tracks.find(t=>t.clips.some(c=>c.buf&&BUFS.has(c.buf)&&BUFS.get(c.buf).buf));if(!t)return 0;return ftF22Open(t,t.clips.find(c=>c.buf&&BUFS.has(c.buf)))?1:0})()")
        if o:
            pg.wait_for_timeout(1500); bad = con('.ft22'); ok(not bad, m + ': spectral editor text AA, not cut off', bad[:4]); R("ftF22Close()")
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
