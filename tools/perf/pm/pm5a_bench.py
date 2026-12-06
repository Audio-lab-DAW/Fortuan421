#!/usr/bin/env python3
"""Task PM 5a: per-call cost and pixels of the harmonic ruler (NI_hrDraw) before and after its kept piano list, on the Map strip's
real spectrum box while playing (stand-in 421Thalamus feed), in one page: the old function's source comes from OLD.html.
Each draw goes onto a copy of the real spectrum picture and is followed by a 1-pixel readback so the raster is counted.
  python3 tools/perf/pm/pm5a_bench.py OLD.html NEW.html [--size 4k|gate]"""
import sys, os, argparse, re, json
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
_pp = open(os.path.join(HERE, 'pm_prof.py'), encoding='utf-8').read(); NBFEED = _pp[_pp.index('NBFEED = """') + 12:_pp.index('"""', _pp.index('NBFEED = """') + 12)]
ap = argparse.ArgumentParser(); ap.add_argument('old'); ap.add_argument('new'); ap.add_argument('--size', default='4k')
a = ap.parse_args()
o = open(a.old, encoding='utf-8').read(); i = o.index('function NI_hrDraw('); j = o.index('NI_HOOKS.harmonicRuler=', i)
OLDFN = o[i:j].replace('function NI_hrDraw(', 'window.__pm5aOld=function(', 1)
CAP = r"""(()=>{const f=NI_hrDraw;window.__pm5aCap=null;NI_hrDraw=function(g,b,pk,o){if(!__pm5aCap&&g.canvas.closest&&g.canvas.closest('#lfMv'))__pm5aCap={g,b:Object.assign({},b),pk:pk.slice(),o:Object.assign({},o),T:g.getTransform()};return f.apply(this,arguments)};window.__pm5aF=f;return 1})()"""
JS = r"""(()=>{const C=__pm5aCap;if(!C)return'no capture';NI_hrDraw=__pm5aF;const src=C.g.canvas,cv=document.createElement('canvas');cv.width=src.width;cv.height=src.height;cv.style.cssText='position:fixed;left:0;top:0;opacity:0;pointer-events:none';document.body.appendChild(cv);
  const g=cv.getContext('2d'),bg=document.createElement('canvas');bg.width=src.width;bg.height=src.height;bg.getContext('2d').drawImage(src,0,0);
  const prep=()=>{g.setTransform(1,0,0,1,0,0);g.globalCompositeOperation='copy';g.drawImage(bg,0,0);g.globalCompositeOperation='source-over';g.setTransform(C.T)};
  const run=(fn)=>{prep();fn(g,C.b,C.pk,C.o)};
  run(__pm5aOld);const A=g.getImageData(0,0,cv.width,cv.height).data;run(NI_hrDraw);const B=g.getImageData(0,0,cv.width,cv.height).data;let diff=0;for(let i=0;i<A.length;i++)if(A[i]!==B[i])diff++;
  const t={old:0,new:0};for(let r=0;r<10;r++)for(const k of(r%2?['new','old']:['old','new'])){const fn=k==='old'?__pm5aOld:NI_hrDraw;const t0=performance.now();for(let i=0;i<100;i++){run(fn);g.getImageData(0,0,1,1)}t[k]+=performance.now()-t0}
  const tp={old:0,new:0};for(let r=0;r<10;r++)for(const k of(r%2?['new','old']:['old','new'])){const fn=k==='old'?__pm5aOld:NI_hrDraw;prep();const t0=performance.now();for(let i=0;i<100;i++)fn(g,C.b,C.pk,C.o);g.getImageData(0,0,1,1);tp[k]+=performance.now()-t0}
  const tk={};{const t0=performance.now();for(let i=0;i<5;i++)NI_key();tk.NI_key=+((performance.now()-t0)/5).toFixed(3)}{const t0=performance.now();for(let i=0;i<300;i++)INS.look();tk.look=+((performance.now()-t0)/300).toFixed(4)}const K=()=>pm5aKb(C.b,f=>C.b.x+C.b.w*Math.log(f/C.b.lo)/Math.log(C.b.hi/C.b.lo),C.b.w*Math.log(2)/12/Math.log(C.b.hi/C.b.lo),NI_hrKey(),INS.look());
  for(const [nm,fn] of [['kbOnly',()=>pm5aKbDraw(g,K(),INS.look())],['clipOnly',()=>{g.save();g.beginPath();g.rect(C.b.x,C.b.y-60,C.b.w,C.b.h+60);g.clip();g.restore()}],['measure5',()=>{g.font='7px '+INS.look().mono;for(let i=0;i<5;i++)g.measureText('A#4 +12 c'+i)}],['fillText5',()=>{g.font='7px '+INS.look().mono;for(let i=0;i<5;i++)g.fillText('A#4 +12 c',100+i*30,50)}],['fillRect130',()=>{for(let i=0;i<130;i++){g.fillStyle=i&1?'rgba(0,0,0,.75)':'rgba(255,255,255,.07)';g.fillRect(i*3,100,2.3,10)}}]]){prep();const t0=performance.now();for(let i=0;i<300;i++)fn();g.getImageData(0,0,1,1);tk[nm]=+((performance.now()-t0)/300).toFixed(4)}
  cv.remove();return JSON.stringify({parts:tk,canvas:cv.width+'x'+cv.height,box:[C.b.w,C.b.h],peaks:C.pk.length,bytes:A.length,diffBytes:diff,
    perCallInclPrepAndRaster:{old:+(t.old/1000).toFixed(4),new:+(t.new/1000).toFixed(4)},scriptOnly:{old:+(tp.old/1000).toFixed(4),new:+(tp.new/1000).toFixed(4)},builds:PM5A.builds})})()"""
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
    pg.evaluate('c=>{AudioLab.run(c)}', NBFEED); pg.wait_for_timeout(1500)
    pg.evaluate('c=>{AudioLab.run(c)}', OLDFN); pg.evaluate("c=>AudioLab.run(c)", CAP); pg.wait_for_timeout(1500)
    print(a.size, 'NI_hrDraw ms a call:', pg.evaluate("c=>AudioLab.run(c)", JS))
    pg.evaluate('__PX.stop()'); b.close()
