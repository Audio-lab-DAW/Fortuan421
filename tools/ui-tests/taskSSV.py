#!/usr/bin/env python3
# for: task SSV
"""Task SSV (16 Dec 2026): the Mixer's pan stereoscopes move on every strip on Optimised (and Full effects), the screens have their
pan line and centre hairline on the first open, no dotted rows in the channel pictures, and the Mixer tab is 20 % smaller with the
master starting higher. 421Thalamus' meter lines are simulated (nbMIn with per-track samples), so the test runs headless.
   python3 tools/ui-tests/taskSSV.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if '/* ===== task SSV (' not in SRC:
    print('task SSV is not in this index.html yet: nothing to test'); sys.exit(0)
root = os.path.dirname(os.path.abspath(F)) or '.'
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
UI0 = {"order": ["arr", "fx", "tr", "map"], "splash": False, "lat3": 1, "glassChecked": 1, "wsShow": False, "p1pAuto": False,
       "scale": 100, "scaleAuto": False, "pm": {"on": True, "st": 2, "user": True}, "mxs": {"cab": False}}
INIT = "(()=>{if(!sessionStorage.getItem('ssv')){sessionStorage.setItem('ssv','1');localStorage.setItem('audiolab-ui',%s)}})();" % json.dumps(json.dumps(UI0))
FAIL = []


def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def app(r):
    u = r.request.url.split('?')[0].replace('https://app.test/', '')
    if u == 'index.html':
        return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
    f = os.path.join(root, u)
    if os.path.isfile(f):
        return r.fulfill(status=200, body=open(f, 'rb').read())
    return r.fulfill(status=404, body=b'')


FEED = """(()=>{NBE.on=true;const ids=S.tracks.map(t=>t.id);let k=0;window.__ssvT=setInterval(()=>{k++;const t=[];for(const id of ids)t.push(.3,.25,.2,.18,.5);
  const e={ev:'meters',sr:48000,n:800,playing:true,ids,t,m:[.3,.3,.2,.2,.5,.3,.3,-14,-14]};
  if(k%3===0){e.ts=ids.map((id,i)=>{let s='';for(let f=0;f<256;f++){const a=Math.round(Math.sin(f/7+k)*100),b=Math.round(Math.sin(f/7+k+.6)*90);s+=String.fromCharCode(a&255,b&255)}return [i,.3,btoa(s)]})}
  nbMIn(e)},16);return 1})()"""
# visible non-selected strips: does the stereoscope engine get a target for their pan screen?
OTHERS = """JSON.stringify((()=>{const w=document.getElementById('mixWin'),ms=w.querySelector('.mxs'),mr=ms.getBoundingClientRect();let on=0,off=0;
  for(const mx of w.querySelectorAll('.mx[data-id]:not(.master)')){if(mx.dataset.id===selT)continue;const r=mx.getBoundingClientRect();if(!r.width||r.right<mr.left||r.left>mr.right)continue;
    const p=mx.querySelector('.mxp[data-k="hp"]');if(!p)continue;if(sseMxCv(p))on++;else off++}return {on,off}})())"""

with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=ARGS, executable_path=os.environ.get('CHROME') or None)
    c = b.new_context(viewport={'width': 1600, 'height': 1000})
    pg = c.new_page()
    errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(app))
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(1500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda e: pg.evaluate("e=>AudioLab.run(e)", e)
    R("openDemoFractals()"); pg.wait_for_timeout(2500)
    # first open, stopped: every pan screen has its pan line and centre hairline
    R("openMixer()"); pg.wait_for_timeout(2000)
    d = json.loads(R("JSON.stringify({hp:document.querySelectorAll('#mixWin .mx:not(.master) .mxp[data-k=\"hp\"]').length,ln:document.querySelectorAll('#mixWin .mx:not(.master) .mxp[data-k=\"hp\"]>.pnsP').length,c:document.querySelectorAll('#mixWin .mx:not(.master) .mxp[data-k=\"hp\"]>.pnsC').length,play:play.on})"))
    ok(not d['play'] and d['hp'] > 3 and d['ln'] == d['hp'] and d['c'] == d['hp'], 'first open (stopped): every Mixer pan screen has its pan line and centre line', d)
    ok(R("UI.msqLag===false"), 'no dotted (missed) rows in the Mixer pictures')
    # the tab: drawn at 80 %, the master starts higher than with the old size
    t = json.loads(R("JSON.stringify((()=>{const w=document.getElementById('mixWin'),t=w.querySelector(':scope>.fwh'),m=w.querySelector('.mx.master');const a={tr:getComputedStyle(t).transform,top:parseFloat(getComputedStyle(m).marginTop),h:m.getBoundingClientRect().height};UI.ssvTab=false;mxFit();const b={tr:getComputedStyle(t).transform,top:parseFloat(getComputedStyle(m).marginTop),h:m.getBoundingClientRect().height};delete UI.ssvTab;mxFit();return {a,b}})())"))
    ok(t['a']['tr'].startswith('matrix(0.8') and t['b']['tr'] in ('none', 'matrix(1, 0, 0, 1, 0, 0)'), 'Mixer tab drawn at 80 %', t)
    ok(t['a']['top'] < t['b']['top'] and t['a']['h'] > t['b']['h'], 'master starts higher and is taller with the smaller tab', t)
    # playing on Optimised with 421Thalamus' samples: the other strips' stereoscopes are drawn too
    pg.keyboard.press('Space'); pg.wait_for_timeout(800)
    R(FEED); pg.wait_for_timeout(1500)
    o = json.loads(R(OTHERS))
    ok(o['on'] >= 3 and o['off'] == 0, 'Optimised, playing: every shown strip\'s stereoscope is drawn (not only the selected one)', o)
    s0 = pg.evaluate("()=>SSE_HOOKS.stat()"); pg.wait_for_timeout(1000); s1 = pg.evaluate("()=>SSE_HOOKS.stat()")
    ok(s1['copy'] - s0['copy'] > 30, 'stereoscope copies keep going while playing', [s0, s1])
    # Lighter: back to the selected strip only (task MXO)
    R("UI.pm.st=1;1"); pg.wait_for_timeout(300)
    o2 = json.loads(R(OTHERS))
    ok(o2['on'] == 0 and o2['off'] >= 3, 'Lighter: only the selected strip keeps its stereoscope', o2)
    R("UI.pm.st=2;clearInterval(window.__ssvT);1")
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('task SSV: %s' % ('FAIL ' + ', '.join(FAIL) if FAIL else 'all ok'))
sys.exit(1 if FAIL else 0)
