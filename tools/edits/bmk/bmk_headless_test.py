#!/usr/bin/env python3
# for: task BMK
"""Headless check of the Fortuan Benchmark: Developer page shown, project sizes, node editing moves dots, a short run writes the
benchmark sections and a second run compares itself. python3 tools/edits/bmk/bmk_headless_test.py [size] [seconds per step]
Needs: pip install playwright, /usr/bin/google-chrome."""
import sys, os, json
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
size = sys.argv[1] if len(sys.argv) > 1 else 'light'; sec = float(sys.argv[2]) if len(sys.argv) > 2 else 2
ok = True
def check(c, m):
    global ok
    print(('ok   ' if c else 'FAIL ') + m); ok = ok and c
with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], headless=True)
    pg = b.new_context(viewport={'width': 1600, 'height': 950}).new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(5000)
    d = pg.evaluate('''()=>{SFB.open();SFB.show('general','dev');const b=document.getElementById('bmkDev');const st=document.getElementById('bmkStart'),cu=document.querySelector('#bmkDev details.bmkCust');const r={start:!!(st&&st.getClientRects().length),cust:!!(cu&&!cu.open),std:BMK_HOOKS.state().STD(),vis:!!(b&&b.getClientRects().length),subs:[...document.querySelectorAll('#sfbSub .sfbS')].map(x=>x.textContent)};document.getElementById('setDone').click();return r}''')
    check(d['start'] and d['cust'] and d['std']['size'] == 'all' and len(d['std']['passes']) == 8 and d['std']['mix'] and d['std']['trace'] == 'every', 'one Start button for the standard run, custom choices folded away')
    check(d['vis'] and d['subs'][-1] == 'Developer', 'Developer is the last sub-page of General and shows the run box ' + json.dumps(d))
    for sz, n in (('light', 8), ('normal', 24), ('heavy', 64)):
        k = pg.evaluate('(s)=>BMK_HOOKS.make(s).tracks.length', sz); check(k == n, f'{sz}: {k} tracks')
    pg.evaluate('()=>BMK_HOOKS.open("normal").then(t=>window.__T=t)'); pg.wait_for_timeout(3000)
    snap = '()=>JSON.stringify([BMK_HOOKS.song().pauto[__T.pad.lanes[0].slice(2)],BMK_HOOKS.song().pauto[__T.lead.lanes[0].slice(2)],__T.bass.clips[0].env.cut])'
    pg.evaluate('()=>{window.__a=(' + snap + ')();BMK_HOOKS.do.nodes({ms:15000,T:__T}).then(()=>window.__nd=1)}')
    pg.wait_for_function('()=>window.__nd', timeout=60000)
    check(pg.evaluate('()=>(' + snap + ')()!==__a'), 'node editing moved envelope dots')
    pg.evaluate('(s)=>{for(const x of BMK_HOOKS.state().STEPS)x[2]=s}', sec)
    for k in range(2):
        pg.evaluate("(a)=>{BMK_HOOKS.run({size:a[0],passes:[\"full\"],push:true,mix:a[1],trace:\"off\",keep:false})}", [size, k == 1])
        pg.wait_for_timeout(8000); pg.wait_for_function('()=>!BMK_HOOKS.state().run', timeout=900000, polling=1000)
    txt = pg.evaluate('()=>(BMK_HOOKS.state().last||[]).map(r=>r.txt).join("\\n")')
    check(txt.startswith('FORTUAN BENCHMARK B1'), 'report starts with the benchmark header')
    check('== WINDOW STEPS' in txt and 'Push: always' not in txt, 'window steps section ' + (txt[txt.find('== WINDOW STEPS'):][:700] if '== WINDOW STEPS' in txt else ''))
    check('== BENCHMARK STEPS' in txt and txt.count('BENCH: ') >= 11, 'per-step table and step marks')
    check('Computer: ' in txt and 'test T2' in txt and 'Push simulated' in txt, 'Computer line, test version, Push noted')
    check(sum(1 for r in pg.evaluate('()=>BMK_HOOKS.state().last||[]') if r.get('pass')=='mixer') == 1, 'Mixer pass ran')
    check('last run: Fortuan' in txt, 'second run compares itself with the first')
    check(not [t for t in pg.evaluate('()=>[...document.querySelectorAll("#ptl .ptab")].map(b=>b.textContent.replace(/[●✕]/g,"").trim())') if t.startswith('Fortuan Benchmark')], 'benchmark tab closed after the run')
    check(not errs, 'no page errors ' + json.dumps(errs[:3]))
    b.close()
sys.exit(0 if ok else 1)
