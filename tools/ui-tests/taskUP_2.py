#!/usr/bin/env python3
# for: task UP
"""Task UP2 (lane U, polish pass area 2): track headers at every height, the arrangement and clips, at 2194x1139 at 1.75x, dark and Light.
   Pins: header controls never overlap or leave the header (46 to 160 px); header text AA in dark (disabled controls aside); the group fold
   arrow takes the strip's dark ink; clip names reach AA on their clips in Light (every track colour); the empty-lane hint is AA in dark.
   Screenshots in the out dir.   python3 tools/ui-tests/taskUP_2.py [index.html] [out dir]"""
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
OVL = """()=>{const out=[];const H=[...document.querySelectorAll('#hdrin .hdr')].slice(0,6);for(const h of H){const hr=h.getBoundingClientRect();
 const kids=[...h.querySelectorAll('button,.hb,.lfpw,.kn,.nm')].filter(e=>{const r=e.getBoundingClientRect();if(!r.width||!r.height||getComputedStyle(e).visibility==='hidden')return false;
  for(let p=e.parentElement;p&&p!==h;p=p.parentElement){const cs=getComputedStyle(p);if(cs.overflow==='hidden'){const q=p.getBoundingClientRect();if(r.top>=q.bottom-1||r.bottom<=q.top+1)return false}}return true});
 for(let i=0;i<kids.length;i++){const a=kids[i].getBoundingClientRect();if(a.bottom>hr.bottom+1.5||a.right>hr.right+1.5)out.push(['OUT',kids[i].className+'',Math.round(a.bottom-hr.bottom)]);
  for(let j=i+1;j<kids.length;j++){if(kids[i].contains(kids[j])||kids[j].contains(kids[i]))continue;const b=kids[j].getBoundingClientRect();const ox=Math.min(a.right,b.right)-Math.max(a.left,b.left),oy=Math.min(a.bottom,b.bottom)-Math.max(a.top,b.top);if(ox>1.5&&oy>1.5)out.push(['OVL',kids[i].className+'',kids[j].className+''])}}}return out}"""
CR = "(a,b)=>{const L=rLum(a),M=rLum(b);return(Math.max(L,M)+.05)/(Math.min(L,M)+.05)}"
with sync_playwright() as p:
    b = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    pg = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsScr','ws']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("!!document.getElementById('upCss2')&&typeof upClipInk==='function'&&typeof upHint==='function'"), 'the UP2 block is in')
    for m in ('dark', 'light'):
        if m == 'light': R(LIGHT); pg.wait_for_timeout(700)
        for th in (46, 70, 114, 160):
            R("V.th=%d;renderHeaders();drawArr()" % th); pg.wait_for_timeout(200)
            ov = pg.evaluate(OVL); ok(not ov, '%s %d px: header controls do not overlap or leave the header' % (m, th), ov[:4])
            if m == 'dark':
                cut = R("[...document.querySelectorAll('#hdrin .nm')].filter(e=>{e.scrollIntoView({block:'nearest'});e.dispatchEvent(new PointerEvent('pointerover',{bubbles:true}));return e.scrollWidth>e.clientWidth+1&&!e.title.startsWith(e.textContent.trim())}).map(e=>e.textContent)")
                ok(not cut, 'dark %d px: a cut-off track name gives its full name in the tooltip' % th, cut[:4])
                # task API (UP R10): the name loop above scrolls the headers (UP18's guard moves the scroll to V.y a frame later);
                # back to the top and settled before the ink finder, or rows scrolled away read as cut off (flaky on slow runners)
                R("V.y=0;renderHeaders();drawArr();for(let e=hdrin;e;e=e.parentElement)if(e.scrollTop)e.scrollTop=0;document.scrollingElement.scrollTop=0"); pg.wait_for_timeout(400)
                bad = [r for r in pg.evaluate(CON, '#hdrin') if 'zna' not in str(r[1]) and not (r[1] == 'nm' and r[6] == 'CLIP' and float(r[2]) >= 4.5)]
                ok(not bad, 'dark %d px: header text AA and not cut off' % th, bad[:4])
        R("V.th=114;V.y=0;renderHeaders();drawArr();for(let e=hdrin;e;e=e.parentElement)if(e.scrollTop)e.scrollTop=0;document.scrollingElement.scrollTop=0"); pg.wait_for_timeout(300)
        y = max(0, pg.evaluate("()=>document.getElementById('hdrin').parentElement.getBoundingClientRect().top"))
        pg.screenshot(timeout=240000, animations='disabled', path=os.path.join(OUT, 'up2_arr_%s.png' % m), clip={'x': 0, 'y': y, 'width': 1300, 'height': 520})
        fc = R("(()=>{const e=document.querySelector('#hdrin .gfold');return e?getComputedStyle(e).color:''})()")
        ok(fc.startswith('rgba(0, 0, 0'), m + ': the group fold arrow uses the strip ink', fc)
        if m == 'dark':
            r = R("(" + CR + ")(upHint(),LOOK.tm.lane0)")
            ok(r >= 4.5, 'dark: the empty-lane hint is AA on the lane', r)
        else:
            rows = R("""(()=>{const cr=""" + CR + """,lane=LOOK.tm.lane0,a=Math.min(1,(LOOK.tm.clipA||.36)*dsBody()),out=[];
              const mix=(c,k)=>{const A=hexRGB(c),B=hexRGB(lane);return'#'+A.map((v,i)=>Math.round(v*k+B[i]*(1-k)).toString(16).padStart(2,'0')).join('')};
              const hx=s=>s.startsWith('#')?s:'#'+s.match(/\\d+/g).slice(0,3).map(v=>(+v).toString(16).padStart(2,'0')).join('');
              for(const t of S.tracks){const col=TH.cmix?thMix(t.color):t.color;if(!/^#[0-9a-f]{6}$/i.test(col))continue;const r=cr(hx(upClipInk(col)),mix(col,a));if(r<4.5)out.push([t.name,col,r.toFixed(2)])}return out})()""")
            ok(not rows, 'light: clip names are AA on their clips for every track colour', rows[:5])
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
