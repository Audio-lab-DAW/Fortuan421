#!/usr/bin/env python3
"""Task EQS: per-call cost of the Pro EQ's display (vizEQ2, Post, playing, PM 2b's cache on): the spectrum from the web analyser
(web) vs from 421Thalamus's report (eng: a stand-in report fed every draw, as fresh data), interleaved in one page; each draw is
followed by a 1-pixel readback so the raster is counted. Built on tools/perf/pm/pm2b_bench.py.
  python3 tools/feature-lab/eqs/eqs_bench.py [index.html] [--size 4k|gate] [--an post|prepost]"""
import sys, os, argparse
HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'perf', 'pm'); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
ap = argparse.ArgumentParser(); ap.add_argument('index', nargs='?', default='index.html'); ap.add_argument('--size', default='4k'); ap.add_argument('--an', default='post')
a = ap.parse_args()
ADD = r"""(()=>{const t=curT();t.fx.unshift(mkFx('eq'));selectTrack(t.id);changed();const b=document.getElementById('fxHide');if(b&&b.getAttribute('aria-expanded')!=='true')b.click();return 1})()"""
JS = r"""(()=>{const cv=[...VIZ].find(c=>c.isConnected&&cvVis(c)&&c.dataset.t==='eq');if(!cv)return 'no EQ shown';const f=curT().fx.find(x=>x.id===cv.dataset.id),X=vizInst(f),o={web:0,eng:0};f.p.an='AN';
  /* the same picture both ways: the report is made from what the web analyser holds now (the loudest bin of each point's band) */
  const mk=an=>{const S=INS.fft(an),ny=ctx.sampleRate/2,N=S.length,K=Math.log(2200)/199;let q='';for(let i=0;i<200;i++){const lo=10*Math.exp(K*(i-.5)),hi=10*Math.exp(K*(i+.5));let k0=Math.max(1,Math.ceil(lo/ny*N)),k1=Math.min(N-1,Math.floor(hi/ny*N));if(k1<k0)k0=k1=Math.min(N-1,Math.round(10*Math.exp(K*i)/ny*N));let m=-300;for(let k=k0;k<=k1;k++)m=Math.max(m,S[k]);q+=String.fromCharCode(Math.max(0,Math.min(255,Math.round((12-m)*2))))}return btoa(q)};
  const B=mk(X.an),B2=mk(X.pre),id=String(f.id);
const was={on:NBE.on,caps:EQSN.caps};const feed=()=>eqsIn({eqs:{[id]:[B,B2]}});
  const one=eng=>{if(eng){NBE.on=true;EQSN.caps=true;if(eng===1)feed()}else{NBE.on=was.on;EQSN.caps=was.caps}const{g,w,h}=fit(cv);vizEQ2(g,w,h,f,X);g.getImageData(0,0,1,1)};
  for(let i=0;i<20;i++){one(0);one(1)}EQSN.d.clear();feed();for(let i=0;i<12;i++)feed();/* smoothed to the report's level */
  for(let r=0;r<8;r++)for(const e of(r%2?[1,0]:[0,1])){feed();const t0=performance.now();for(let i=0;i<120;i++)one(e?2:0);o[e?'eng':'web']+=performance.now()-t0}
  const tf=performance.now();for(let i=0;i<1000;i++)feed();const fe=(performance.now()-tf)/1000;NBE.on=was.on;EQSN.caps=was.caps;EQSN.want.clear();return JSON.stringify({feedMsPerReport:+fe.toFixed(4),size:cv.width+'x'+cv.height,an:f.p.an,web:+(o.web/960).toFixed(4),eng:+(o.eng/960).toFixed(4)})})()"""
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
    print(a.size, 'ms a vizEQ2 call incl. raster (web analyser vs 421Thalamus report):', pg.evaluate("c=>AudioLab.run(c)", JS.replace('AN', a.an)))
    pg.evaluate('__PX.stop()'); b.close()
