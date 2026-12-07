#!/usr/bin/env python3
# NOT a gate test: api15b.py is not applied (measured no gain); run on a copy patched with api15b.py
"""Task API-15b (speed row 15): a playhead-only move rebuilds the glass engine's scene pyramid only in a band around the playhead
(stats.phBand), or not at all when the band touches no glass (stats.phSkip); the picture equals a full rebuild.
python3 tools/ui-tests/taskAPI_15b.py [index.html]"""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"]
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
JS = r"""(o)=>{const c=document.createElement('canvas');c.style.cssText='position:fixed;left:0;top:0;width:1200px;height:800px;z-index:99999';document.body.appendChild(c);
const g=AudioLabGlass.create(c,{level:'glass',maxDpr:1,kinds:{docked:{shadow:0,tint:0,fixed:true,edges:'auto'}}});if(g.mode!=='gl'){c.remove();return{mode:g.mode}}
const lanes=[],clips=[];for(let i=0;i<8;i++){lanes.push({y:i*100,h:100,color:[i/8,0.2,1-i/8]});for(let j=0;j<6;j++)clips.push({x:j*200+(i*37%90),y:i*100+10,w:120,h:80,color:[1-j/6,j/6,0.5]})}
g.setScene({lanes,clips,bg:[0.05,0.05,0.08],playheadColor:[1,1,1],playheadW:3});g.setView({scrollX:0,zoom:1});
g.addPanel({id:'p',rect:o.rect,radius:0,kind:o.kind});
const rd=()=>{const gl=g.gl;gl.bindFramebuffer(gl.FRAMEBUFFER,null);const a=new Uint8Array(1200*800*4);gl.readPixels(0,0,1200,800,gl.RGBA,gl.UNSIGNED_BYTE,a);return a};
g.setPlayhead(o.a);g.render(0);g.render(1000);g.setPlayhead(o.a+5);g.render(2000);
const s0=Object.assign({},g.stats);g.setPlayhead(o.b);const drew=g.render(3000);const A=rd();const s1=Object.assign({},g.stats);
g.debug.rebuild();g.debug.draw();const B=rd();let mx=0,n=0;for(let i=0;i<A.length;i++){const d=Math.abs(A[i]-B[i]);if(d>mx)mx=d;if(d>2)n++}
g.destroy();c.remove();return{mode:'gl',drew,band:(s1.phBand||0)-(s0.phBand||0),skip:(s1.phSkip||0)-(s0.phSkip||0),pyr:s1.pyramids-s0.pyramids,mx,n}}"""
with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1300, 'height': 900}); pg = ctx.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLabGlass&&window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(2000)
    r = pg.evaluate(JS, dict(rect={'x': 0, 'y': 560, 'w': 1200, 'h': 240}, kind='docked', a=300, b=312))
    if r.get('mode') != 'gl':
        print('skip: no WebGL2 here (', r, ')')
    else:
        ok(r['band'] == 1 and r['pyr'] == 1, 'docked panel, playhead under it: band rebuild', r)
        ok(r['n'] == 0, 'band picture equals a full rebuild', r)
        r = pg.evaluate(JS, dict(rect={'x': 800, 'y': 0, 'w': 400, 'h': 800}, kind='docked', a=100, b=112))
        ok(r['skip'] == 1 and r['pyr'] == 0, 'playhead far from the glass: no rebuild', r)
        ok(r['n'] == 0, 'skipped picture equals a full rebuild', r)
        r = pg.evaluate(JS, dict(rect={'x': 200, 'y': 200, 'w': 500, 'h': 300}, kind='window', a=300, b=310))
        ok(r['band'] == 1 and r['n'] == 0, 'moving panel (no regions): full-height band, same picture', r)
        r = pg.evaluate(JS, dict(rect={'x': 0, 'y': 560, 'w': 1200, 'h': 240}, kind='docked', a=100, b=1000))
        ok(r['band'] == 0 and r['pyr'] == 1 and r['n'] == 0, 'big jump: full rebuild', r)
    ok(not errs, 'no page errors', errs)
    b.close()
print('PASS' if not FAIL else 'FAIL: ' + ', '.join(FAIL)); sys.exit(1 if FAIL else 0)
