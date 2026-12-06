#!/usr/bin/env python3
"""Task PM 2b: per-call cost of the Pro EQ's display (vizEQ2, spectrum on, playing), still-part cache on vs off (UI.pm2a),
interleaved in one page; each draw is followed by a 1-pixel readback so the raster is counted.
  python3 tools/perf/pm/pm2b_bench.py [index.html] [--size 4k|gate]"""
import sys, os, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
ap = argparse.ArgumentParser(); ap.add_argument('index', nargs='?', default='index.html'); ap.add_argument('--size', default='4k')
a = ap.parse_args()
ADD = r"""(()=>{const t=curT();t.fx.unshift(mkFx('eq'));selectTrack(t.id);changed();const b=document.getElementById('fxHide');if(b&&b.getAttribute('aria-expanded')!=='true')b.click();return 1})()"""
JS = r"""(()=>{const cv=[...VIZ].find(c=>c.isConnected&&cvVis(c)&&c.dataset.t==='eq');if(!cv)return JSON.stringify([...VIZ].map(c=>[c.dataset.t,c.isConnected,cvVis(c),c.width])).slice(0,600)+" cur "+curT().name+" "+curT().fx.map(x=>x.type);const f=curT().fx.find(x=>x.id===cv.dataset.id),X=vizInst(f),o={on:0,off:0};
  const one=()=>{const{g,w,h}=fit(cv);vizEQ2(g,w,h,f,X);g.getImageData(0,0,1,1)};for(let i=0;i<20;i++){UI.pm2a=false;one();delete UI.pm2a;one()}
  for(let r=0;r<8;r++)for(const on of(r%2?[1,0]:[0,1])){if(on)delete UI.pm2a;else UI.pm2a=false;const t0=performance.now();for(let i=0;i<120;i++)one();o[on?'on':'off']+=performance.now()-t0}
  delete UI.pm2a;return JSON.stringify({size:cv.width+'x'+cv.height,X:!!X,old:+(o.off/960).toFixed(4),new:+(o.on/960).toFixed(4)})})()"""
with sync_playwright() as pw:
    from alsong import alsong
    s = fb.SIZES[a.size]; src = open(a.index, encoding='utf-8').read()
    b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
    cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
    pg = cx.new_page(); pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
    pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, '..', 'px_measure.js'), encoding='utf-8').read())
    pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=16, glass='solid'))
    pg.evaluate("c=>AudioLab.run(c)", ADD); pg.wait_for_timeout(1500)
    pg.evaluate('b=>__PX.play(b)', 16); pg.wait_for_timeout(2500)
    print(a.size, 'ms a vizEQ2 call incl. raster (old = cache off, new = cache on):', pg.evaluate("c=>AudioLab.run(c)", JS))
    pg.evaluate('__PX.stop()'); b.close()
