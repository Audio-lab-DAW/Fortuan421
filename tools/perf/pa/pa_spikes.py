#!/usr/bin/env python3
"""Task PA: drawArr ms per call while following (frame_budget setup, 4k), with clip-picture cache misses and UVT.why per call: finds spikes.  python3 tools/perf/pa/pa_spikes.py [index.html]"""
import sys, os
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','..'))
sys.path.insert(0, os.path.join(ROOT,'tools','test-songs')); sys.path.insert(0, os.path.join(ROOT,'tools','perf'))
from alsong import alsong
from playwright.sync_api import sync_playwright
from frame_budget import SIZES
s=SIZES['4k']; src=open(sys.argv[1] if len(sys.argv)>1 else os.path.join(ROOT,'index.html'),encoding='utf-8').read()
with sync_playwright() as pw:
    b=pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required','--use-angle=swiftshader','--enable-unsafe-swiftshader'])
    cx=b.new_context(viewport={'width':s['w'],'height':s['h']},device_scale_factor=s['dsf']); pg=cx.new_page()
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000); pg.wait_for_timeout(7000)
    pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT,'tools','perf','px_measure.js'),encoding='utf-8').read())
    pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'],full=True,mixer=True,devices=True,bars=16,beat=0,glass='solid'))
    pg.evaluate('b=>__PX.play(b)',0); pg.wait_for_timeout(2500)
    pg.evaluate('''()=>AudioLab.run(`window.__sp=[];const f=drawArr;const oc=document.createElement;let nc=0;const gc=HTMLCanvasElement.prototype.getContext;
      const _s=CLC.set.bind(CLC);CLC.set=function(k,v){window.__nn=(window.__nn||0)+1;return _s(k,v)};
      drawArr=function(p){const a=performance.now(),n0=window.__nn||0,k0=[...CLC.values()].map(e=>e.key).join('');const r=f.apply(this,arguments);const k1=[...CLC.values()].map(e=>e.key).join('');__sp.push([+(performance.now()-a).toFixed(2),(window.__nn||0)-n0,k0===k1?0:1,UVT.why]);return r}`)''')
    pg.wait_for_timeout(6000); r=pg.evaluate('()=>AudioLab.run("window.__sp")'); b.close()
    for x in r: print(x)
