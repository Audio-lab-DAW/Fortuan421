#!/usr/bin/env python3
"""Task PM 3b: per-call cost of the mixer's ticks at rest, rest gate on vs off, interleaved in one page (the cloud's
whole-page numbers swing too much for a change this size). python3 tools/perf/pm/pm3b_bench.py [index.html] [--size 4k]"""
import sys, os, argparse, json
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
ap = argparse.ArgumentParser(); ap.add_argument('index', nargs='?', default='index.html'); ap.add_argument('--size', default='4k')
a = ap.parse_args()
JS = r"""()=>{const w=document.getElementById('mixWin'),R={};const save=PM3A.rest;FRN=FRN-(FRN%4);/* even and a 4th frame: every tick works */
  const T={mxsTick:()=>mxsTick(),w9PanTick:()=>w9PanTick(w),inmVis:()=>{const ms=w.querySelector('.mxs');if(ms&&(++T.k%30===0))ms._inmG=null;return inmVis()},k:0};
  for(const n of['mxsTick','w9PanTick','inmVis']){const o={on:0,off:0};for(let r=0;r<6;r++)for(const rest of(r%2?[1,0]:[0,1])){PM3A.rest=rest;const t0=performance.now();for(let i=0;i<240;i++){T[n]();if(i%16===0)void document.body.offsetHeight}o[rest?'on':'off']+=performance.now()-t0}
    R[n]={atRest:+(o.on/1440).toFixed(4),full:+(o.off/1440).toFixed(4)}}
  PM3A.rest=save;return JSON.stringify(R)}"""
with sync_playwright() as pw:
    from alsong import alsong
    s = fb.SIZES[a.size]; src = open(a.index, encoding='utf-8').read()
    b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
    cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
    pg = cx.new_page(); pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
    pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, '..', 'px_measure.js'), encoding='utf-8').read())
    pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=16, glass='solid'))
    pg.evaluate('b=>__PX.play(b)', 16); pg.wait_for_timeout(2500); pg.evaluate('__PX.stop()'); pg.wait_for_timeout(5000)
    print(a.size, 'ms a call (rest gate on = at rest / off = the old full pass):', pg.evaluate("c=>AudioLab.run(c)", '(' + JS + ')()'))
    b.close()
