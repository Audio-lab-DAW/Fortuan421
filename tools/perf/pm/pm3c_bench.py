#!/usr/bin/env python3
"""Task PM 3c: w9PanTick (pans' stereoscope) per call while playing, old vs new interleaved in one page.
python3 tools/perf/pm/pm3c_bench.py OLD.html NEW.html [--size 4k]
Loads NEW, defines the OLD w9PanTick/w9PanDraw beside it (w9PanTickO/w9PanDrawO), marks every strip visible (the cloud
window is too short for the strips' pictures, which LT H15 uses as the visibility test), and times a frame-like
sequence: a mixer style write (as the meters do), the tick, another write, then the frame's layout (offsetHeight)."""
import sys, os, re, argparse, json
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
ap = argparse.ArgumentParser(); ap.add_argument('old'); ap.add_argument('new'); ap.add_argument('--size', default='4k'); a = ap.parse_args()
old = open(a.old, encoding='utf-8').read()
def fn(name):
    m = re.search(r'^function ' + name + r'\(.*?(?=^\S)', old, re.S | re.M); assert m, name; return m.group(0)
OLDSRC = (fn('w9PanTick') + fn('w9PanDraw')).replace('function w9PanTick(', 'function w9PanTickO(').replace('function w9PanDraw(', 'function w9PanDrawO(').replace('w9PanDraw(p,F', 'w9PanDrawO(p,F')
OLDSRC = OLDSRC.replace('function w9PanTickO(', 'window.w9PanTickO=function(').replace('function w9PanDrawO(', 'window.w9PanDrawO=function(')
JS = r"""(()=>{const w=document.getElementById('mixWin'),ms=w.querySelector('.mxs');for(const c of w.querySelectorAll('.mx canvas'))CVIS.set(c,true);
  const veils=[...w.querySelectorAll('.mx[data-id]:not(.master) .fv')],R={};let k=0;
  const dirty=lay=>{k++;for(const v of veils){if(lay)v.style.paddingTop=(k&1)+'px';else v.style.opacity=(k&1)?'0.999':''}};
  const T={old:()=>w9PanTickO(w),new:()=>w9PanTick.__ltpN?w9PanTick.__ltpN(w):w9PanTick(w)};
  for(const lay of[0,1]){const o={old:0,new:0};for(let r=0;r<8;r++)for(const n of(r%2?['new','old']:['old','new'])){T[n]();void document.body.offsetHeight;
      const t0=performance.now();for(let i=0;i<60;i++){dirty(lay);T[n]();dirty(lay);void document.body.offsetHeight}o[n]+=performance.now()-t0}
    for(const v of veils){v.style.paddingTop='';v.style.opacity=''}
    R[lay?'layoutWrite':'styleWrite']={old:+(o.old/480).toFixed(4),new:+(o.new/480).toFixed(4)}}
  R.strips=veils.length;R.builds=PM3C.builds;R.geo=PM3C.geo;return JSON.stringify(R)})()"""
with sync_playwright() as pw:
    from alsong import alsong
    s = fb.SIZES[a.size]; src = open(a.new, encoding='utf-8').read()
    b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
    cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
    pg = cx.new_page(); pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
    pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, '..', 'px_measure.js'), encoding='utf-8').read())
    pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=16, glass='solid'))
    pg.evaluate('b=>__PX.play(b)', 16); pg.wait_for_timeout(2500)
    pg.evaluate('c=>AudioLab.run(c)', OLDSRC)
    print(a.size, 'ms a frame-like sequence (write, tick, write, layout), playing:', pg.evaluate('c=>AudioLab.run(c)', JS))
    b.close()
