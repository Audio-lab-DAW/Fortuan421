#!/usr/bin/env python3
# for: task UP
"""Task UP15 (lane U, polish pass round 2, area 7): the bell's notification list, the browsers and the metronome setup at 2194x1139
   at 1.75x, dark and Light.
   Pins: every row of Recent notifications shows its whole message (no 90-character cut) and keeps its time line; no text in the list
   under AA, read rows included; a cut browser description gets its whole text as a tooltip on hover; the Instrument Browser, New
   project, metronome setup and the keys sheet have no text under AA or cut off; no page errors.
   python3 tools/ui-tests/taskUP_15.py [index.html]"""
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
# for: task API-UP15b (7 Dec): the start-up glass check (fps < 45 on a slow runner) switches to light glass and shows a notice mid-test: mark it done
# for: task API-UP15c (7 Dec): the app reads saved UI only when it has a 4-entry 'order', so glassChecked needs it (default order)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))}"
# (API, 7 Dec) on a runner with 4 cores the start-up 'below 15 frames per second' Light mode notice lands mid-test and shifts the rows: report 8 cores
INIT += ";Object.defineProperty(navigator,'hardwareConcurrency',{get:()=>8})"
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
LONG = 'Long message: the render of Project 1 finished, and the stems were written next to the mix in the same folder as before.'
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss15')"), 'the UP15 block is in')
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        for k in range(2):  # the second time the earlier rows are read (lfSeen)
            R("(notify({text:%r,kind:'done'}),notify({text:'Saved Project 1',kind:'done'}),ovnLog(),1)" % (LONG + ' ' + m + str(k))); pg.wait_for_timeout(600)
            rows = R("(()=>{const L=OVN.log.slice(-12).reverse();return [...ctxm.querySelectorAll('[data-i]')].filter(b=>+b.dataset.i>0).map((b,i)=>[L[i]&&L[i].text,(b.querySelector('.mlab').firstChild||{}).textContent,!!b.querySelector('.msub')&&b.querySelector('.msub').textContent.trim().length>0,b.classList.contains('lfSeen')])})()")
            ok(rows and all(a == t and s for a, t, s, _ in rows), '%s: notification list: whole messages, each with its time (pass %d)' % (m, k), [r for r in rows if r[0] != r[1] or not r[2]][:2])
            if k: ok(any(r[3] for r in rows), m + ': some rows are read (lfSeen)')
            try: pg.wait_for_function("()=>{let o=1;for(let n=document.getElementById('ctxm');n&&n.nodeType===1;n=n.parentElement)o*=+getComputedStyle(n).opacity;return o>0.99}", timeout=8000)  # slow runner: the list may still fade in
            except Exception: pass
            bad = pg.evaluate(CON, '#ctxm')
            # for: task API-UP15c (7 Dec): in full glass right after Light the runner can stall the fade-in for 4 s or more (ratio 1.00 = still transparent): look again, up to 30 s (the fade waits for the first painted frame)
            for _ in range(30):
                if not bad or any(x[2] != '1.00' for x in bad): break
                pg.wait_for_timeout(1000); bad = pg.evaluate(CON, '#ctxm')
            ok(not bad, '%s: notification list: text AA, not cut off (pass %d)' % (m, k), bad[:4])
            R("closeMenu()"); pg.wait_for_timeout(250)
        for name, op, sel, cl in [('Instrument Browser', "(openBrowser(),1)", '#ib', "$('#ib').hidden=true"),
                                  ('New project', "(npOpen(),1)", '#np', "$('#np').hidden=true"),
                                  ('metronome setup', "($('#mpat').click(),1)", '#mset', "$('#mset').hidden=true"),
                                  ('keys sheet', "(ovKeysOpen(),1)", '.ovpal, #ovK1', "ovPalClose()")]:
            R(op); pg.wait_for_timeout(800)
            dis = R("[...document.querySelectorAll('button:disabled')].map(b=>b.id).filter(Boolean)")  # disabled controls: no AA rule
            bad = [x for x in pg.evaluate(CON, sel) if not (x[6] == 'CLIP' and sel == '#ib' and x[1] == '') and x[1] not in dis]  # browser descriptions: ellipsis + tooltip
            ok(not bad, '%s: %s: text AA, not cut off' % (m, name), bad[:4])
            if name == 'Instrument Browser':
                h = pg.evaluate("()=>{const s=[...document.querySelectorAll('#ib .ibc small')].find(s=>s.scrollWidth>s.clientWidth+1);if(!s)return null;s.scrollIntoView({block:'center'});const r=s.getBoundingClientRect();return [r.left+r.width/2,r.top+r.height/2,s.textContent]}")
                ok(h is not None, m + ': a long browser description is cut (the case to pin)')
                if h:
                    pg.mouse.move(h[0] / 1, h[1] / 1); pg.wait_for_timeout(200)
                    t = pg.evaluate("t=>{const s=[...document.querySelectorAll('#ib .ibc small')].find(s=>s.textContent===t);return s&&s.title}", h[2])
                    ok(t == h[2], m + ': the cut description shows whole as a tooltip', t)
            R(cl); pg.wait_for_timeout(250)
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
