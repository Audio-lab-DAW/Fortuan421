#!/usr/bin/env python3
# for: task SXA
"""Task SXA (Ilja, 16 Dec 2026): no logo is cut off by accident, at any window size, DPR or interface size.
   A) The transport Settings mark (task SM, #smC in #bLogo): every drawn pixel lies inside the canvas with a margin,
      and inside every clipping ancestor (the bar), closed and open, at DPR 1 / 1.25 / 1.5 / 2 and interface sizes
      75 / 90 / 100 / 125 / 150 %. Also after a measurement taken while the button was off its place (a transform,
      as during a move), which is what cut the mark at the bottom before SXA.
   B) The Settings card (bottom left of the Settings menu): the axolotl replaced the moving planets. Looks 1 (Whole)
      and 2 (Head) are fitted: the axolotl's box (SXA_HOOKS.BOX, fractions of the picture) lies inside the card with a
      margin and above the name. Looks 3 (Rising) and 4 (Scene) are cut by the card's edge ON PURPOSE (not checked for
      clipping, only that the picture is there and covers the card). The planets' canvas is hidden and no longer drawn.
   C) The sun of the mark lights the button beside it (#bAI) while the mark is hovered (Ilja 16 Dec: it had got too faint
      to see): the left quarter of that button gets clearly brighter (red channel, the sun is warm).
   python3 tools/ui-tests/taskSXA.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'task SXA' not in SRC:
    print('task SXA is not in this index.html yet: nothing to test')
    sys.exit(0)
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = "if(!sessionStorage.getItem('sxai')){sessionStorage.setItem('sxai','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
FAIL = []


def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


# the mark: drawn pixels of #smC against the canvas and every clipping ancestor (page px)
MARK = r"""()=>{const cv=document.getElementById('smC');if(!cv||!cv.width)return null;const q=cv.getBoundingClientRect();
let L=q.left,T=q.top,R=q.right,B=q.bottom;for(let e=cv.parentElement;e&&e!==document.documentElement;e=e.parentElement){const cs=getComputedStyle(e);
 if(cs.overflowX!=='visible'||cs.overflowY!=='visible'){const z=e.getBoundingClientRect(),sx=z.width/(e.offsetWidth||1),sy=z.height/(e.offsetHeight||1);
  L=Math.max(L,z.left+e.clientLeft*sx);T=Math.max(T,z.top+e.clientTop*sy);R=Math.min(R,z.left+(e.clientLeft+e.clientWidth)*sx);B=Math.min(B,z.top+(e.clientTop+e.clientHeight)*sy)}}
const d=cv.getContext('2d').getImageData(0,0,cv.width,cv.height).data;let x0=1e9,y0=1e9,x1=-1,y1=-1;
for(let y=0;y<cv.height;y++)for(let x=0;x<cv.width;x++)if(d[(y*cv.width+x)*4+3]>8){if(x<x0)x0=x;if(x>x1)x1=x;if(y<y0)y0=y;if(y>y1)y1=y}
if(x1<0)return{empty:true};const kx=q.width/cv.width,ky=q.height/cv.height,m=[q.left+x0*kx,q.top+y0*ky,q.left+(x1+1)*kx,q.top+(y1+1)*ky];
const r=v=>Math.round(v*10)/10;return{mark:m.map(r),vis:[L,T,R,B].map(r),edgePx:x0<1||y0<1||x1>cv.width-2||y1>cv.height-2,
 inside:m[0]>=L-.01&&m[1]>=T-.01&&m[2]<=R+.01&&m[3]<=B+.01}}"""

CARD = r"""()=>{const el=document.querySelector('#setNav .navAtom'),a=el&&el.querySelector('.sxaA'),H=window.SXA_HOOKS;if(!el||!a||!H)return null;
const c=el.getBoundingClientRect(),p=a.getBoundingClientRect(),b=el.querySelector('b.fbWm'),bt=b?b.getBoundingClientRect().top:c.bottom,v=String(el.dataset.sxa);
const bx=v==='2'?H.BOX.head:H.BOX.whole,box=[p.left+bx[0]*p.width,p.top+bx[1]*p.height,p.left+(bx[0]+bx[2])*p.width,p.top+(bx[1]+bx[3])*p.height];
const cv=el.querySelector('canvas.fbmC'),bg=getComputedStyle(a).backgroundImage||'';const r=x=>Math.round(x*10)/10;
return{v,card:[c.left,c.top,c.right,c.bottom].map(r),box:box.map(r),nameTop:r(bt),on:el.classList.contains('sxaOn'),img:/^url\("(data:image\/|blob:)/.test(bg),
 planets:cv?getComputedStyle(cv).display:'none',pic:[p.left,p.top,p.right,p.bottom].map(r)}}"""


def boot(p, w, h, dsf):
    b = p.chromium.launch(args=ARGS)
    pg = b.new_context(viewport={'width': w, 'height': h}, device_scale_factor=dsf).new_page()
    logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:200]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
                                          if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(1500)
    return b, pg, logs


def mark_ok(pg, tag):
    r = None
    for _ in range(4):  # a resize clears the canvas; the mark is drawn again on the next frame
        pg.wait_for_timeout(250)
        r = pg.evaluate(MARK)
        if r and not r.get('empty'):
            break
    ok(bool(r) and not r.get('empty') and not r['edgePx'] and r['inside'], 'mark fits ' + tag, r)


with sync_playwright() as p:
    for (w, h, dsf) in [(1512, 982, 2), (1280, 720, 1), (1440, 900, 1.25), (2194, 1139, 1.5)]:
        b, pg, logs = boot(p, w, h, dsf)
        tag = '%dx%d@%g' % (w, h, dsf)
        for s in (100, 90, 75, 125, 150):
            pg.evaluate("s=>TEN.size(s)", s)
            pg.wait_for_timeout(400)
            mark_ok(pg, '%s size %d (closed)' % (tag, s))
        pg.evaluate("TEN.size(90)")
        pg.wait_for_timeout(400)
        # a measurement taken while the button is off its place (before SXA this left the canvas ending above the mark)
        pg.evaluate("()=>{const b=document.getElementById('bLogo');b.style.setProperty('transform','translateY(6px)','important');AudioLab.run('smSize()');b.style.removeProperty('transform');AudioLab.run('smKick()')}")
        mark_ok(pg, tag + ' after a measurement taken mid-move')
        pg.evaluate("()=>{const b=document.getElementById('bLogo');b.style.setProperty('transform','translateY(-6px)','important');AudioLab.run('smSize()');b.style.removeProperty('transform');AudioLab.run('smKick()')}")
        mark_ok(pg, tag + ' after a measurement taken mid-move (up)')
        if w == 1512:
            pg.evaluate("TEN.size(100)")
            pg.mouse.move(5, h - 5)
            pg.wait_for_timeout(1200)
            q = pg.evaluate("()=>{const a=document.getElementById('bAI').getBoundingClientRect();return {x:a.x+2,y:a.y+3,width:a.width*.25,height:a.height-6}}")
            def red():
                from PIL import Image, ImageStat
                import io
                return ImageStat.Stat(Image.open(io.BytesIO(pg.screenshot(clip=q))).convert('RGB')).mean[0]
            r0 = red()
            bb = pg.evaluate("()=>{const b=document.getElementById('bLogo').getBoundingClientRect();return [b.x+b.width/2,b.y+b.height/2]}")
            pg.mouse.move(bb[0], bb[1])
            pg.wait_for_timeout(1500)
            r1 = red()
            ok(r1 - r0 >= 12, 'the sun lights the button beside the mark: ' + tag, '%.1f -> %.1f' % (r0, r1))
            pg.mouse.move(5, h - 5)
            pg.evaluate("TEN.size(90)")
            pg.wait_for_timeout(400)
        pg.click('#bLogo')
        pg.wait_for_timeout(1100)
        mark_ok(pg, tag + ' open')
        for s in (90, 100, 125):
            pg.evaluate("s=>TEN.size(s)", s)
            pg.wait_for_timeout(700)
            for v in (1, 2, 3, 4):
                pg.evaluate("v=>SXA_HOOKS.set(v)", v)
                pg.wait_for_timeout(150)
                c = pg.evaluate(CARD)
                t = '%s size %d look %d' % (tag, s, v)
                if not c:
                    ok(False, 'card ' + t, 'no card')
                    continue
                ok(c['on'] and c['img'] and c['planets'] == 'none', 'card shows the axolotl, planets hidden: ' + t, c)
                if v in (1, 2):
                    M = 3
                    inside = c['box'][0] >= c['card'][0] + M and c['box'][1] >= c['card'][1] + M and c['box'][2] <= c['card'][2] - M and c['box'][3] <= c['card'][3] - M
                    ok(inside, 'fitted axolotl inside the card with a margin: ' + t, c)
                    if v == 1:
                        ok(c['box'][3] <= c['nameTop'] - 10, 'whole axolotl stays above the name with at least 10 px of open space: ' + t, c)
                else:
                    cov = c['pic'][0] <= c['card'][0] + 1.5 and c['pic'][1] <= c['card'][1] + 1.5 and c['pic'][2] >= c['card'][2] - 1.5 and c['pic'][3] >= c['card'][3] - 1.5  # inside the card's 1 px border
                    ok(cov, 'intended crop: the picture covers the card (no bare edge): ' + t, c)
            mark_ok(pg, '%s size %d open' % (tag, s))
        if 'TOP' not in os.environ:
            pg.evaluate("SXA_HOOKS.set(1)")
            pg.locator('#setNav .navAtom').screenshot(path=os.path.join(OUT, 'sxa_card_%d.png' % w))
        ok(not logs, 'no page errors ' + tag, logs)
        b.close()
print('%d failed' % len(FAIL) if FAIL else 'all passed')
sys.exit(1 if FAIL else 0)
