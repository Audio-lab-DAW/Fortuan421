#!/usr/bin/env python3
# for: v0.904 (task API-3; API 7 Dec: no index.html commit names API-3, so the gate skipped this test)
"""Task UP20 (polish pass round 5, done by task API): Proxima Centauri's Plain view at 2194x1139 at 1.75x, dark and Light.
   Pins: the Cockpit / Plain switch and Preview show their whole word; the 'plays in 421Thalamus only' note does not overlap them;
   the amplifiers' Selected buttons (Bend, Lattice, Beam) show their whole word; no page errors.
   python3 tools/ui-tests/taskUP_20.py [index.html]"""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:400]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
OPEN = "UI.as4View='plain';UI.as4Fold={mode:true,reactor:true,amps:true,focus:true,tx:true,abd:true,field:true,motion:true,env:true,global:true};renderFx()"
CUT = """(()=>{const d=document.querySelector('#fxin .as4d');if(!d)return null;const out=[];
  for(const e of d.querySelectorAll('button')){const t=e.textContent.trim();if(!/^(Cockpit|Plain|Preview|Bend|Lattice|Beam)$/.test(t))continue;out.push([t,e.scrollWidth-e.clientWidth])}
  const n=d.querySelector('.as4cv>.as4cn'),h=d.querySelector('.as4cv>.as4hear');let lap=null;
  if(n&&h){const a=n.getBoundingClientRect(),b=h.getBoundingClientRect();lap=!(a.right<=b.left||b.right<=a.left||a.bottom<=b.top||b.bottom<=a.top)}
  return {cut:out,lap}})()"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3000)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]}); pg.wait_for_timeout(500)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss20')"), 'the UP20 block is in')
    R("runCommand('inst.acen.add');" + OPEN); pg.wait_for_timeout(700)
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700); R(OPEN); pg.wait_for_timeout(500)
        r = R(CUT)
        ok(r and len(r['cut']) >= 6 and all(w <= 1 for _, w in r['cut']), m + ': Cockpit, Plain, Preview, Bend, Lattice, Beam show their whole word', r and r['cut'])
        ok(r and r['lap'] is False, m + ': the 421Thalamus note does not overlap Preview', r and r['lap'])
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
