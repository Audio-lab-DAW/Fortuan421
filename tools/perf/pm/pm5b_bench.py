#!/usr/bin/env python3
"""Task PM 5b: the Map strip at a given screen rate in page, playing with a stand-in 421Thalamus that sends one meter line every
4th frame at 240 Hz (60 a second, as on the Mac). lfMvTick's halving is replayed (a draw every other frame), lfMvFrame is called
with the clock stepped 1000/hz ms and timed (a 1-pixel readback of the spectrum canvas after each draw counts the raster).
A/B interleaved in two pages.  python3 tools/perf/pm/pm5b_bench.py OLD.html NEW.html [--size 4k|gate] [--hz 240] [--n 960] [--rounds 3]
--inpage: NEW only, one page, blocks with pm5bSkip switched off (= before) and on, interleaved (cross-page runs swing +-40 %)."""
import sys, os, argparse, json, statistics
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
_pp = open(os.path.join(HERE, 'pm_prof.py'), encoding='utf-8').read(); NBFEED = _pp[_pp.index('NBFEED = """') + 12:_pp.index('"""', _pp.index('NBFEED = """') + 12)]
NBFEED = NBFEED.replace('setInterval(', 'window.__pmFeed=setInterval(', 1)
LOOP = r"""o=>{clearInterval(window.__pmFeed);const lines=[];let g=0;for(let k=0;k<64;k++){let b='';for(let i=0;i<800;i++,g++){const t=g/48000,l=Math.round((.3*Math.sin(2*Math.PI*110*t)+.2*Math.sin(2*Math.PI*1234.5*t))*32767),r=Math.round(.25*Math.sin(2*Math.PI*220*t)*32767);b+=String.fromCharCode(l&255,(l>>8)&255,r&255,(r>>8)&255)}lines.push({s:btoa(b),m:[.5,.45,.2,.18,.6],sr:48000,playing:true})}
 const cv=document.querySelector('#lfMv .anzb [data-m=spec] canvas')||document.querySelector('#lfMv canvas');let t=performance.now(),sk=0,lt=t,ms=0,nd=0;const t0=performance.now();
 for(let i=0;i<o.n;i++){t+=1000/o.hz;if(i%Math.max(1,Math.round(o.hz/60))===0)nbMIn(lines[(i>>2)%64]);if((sk^=1))continue;const dt=Math.min(.1,(t-lt)/1000);lt=t;const a=performance.now();lfMvFrame(LFMV.ov,t,dt);if(cv)cv.getContext('2d').getImageData(0,0,1,1);ms+=performance.now()-a;nd++}
 return JSON.stringify({perFrame:ms/o.n,perDraw:ms/nd,draws:nd,skip:typeof PM5B==='object'?PM5B.skip:null,mods:[...document.querySelectorAll('#lfMv .anzb>*')].map(c=>c.dataset.m+':'+c.firstChild.width+'x'+c.firstChild.height).join(' ')})}"""
INPAGE = r"""o=>{clearInterval(window.__pmFeed);const on=pm5bSkip,off=function(ov,M,w,h,st){st.pmN=1;return false};const T={off:[],on:[]};const f=eval('('+o.loop+')');
 for(let r=0;r<o.rounds*2;r++){const k=(r%4===0||r%4===3)?'off':'on';pm5bSkip=k==='on'?on:off;T[k].push(JSON.parse(f({hz:o.hz,n:o.n})).perFrame)}pm5bSkip=on;
 const med=a=>a.slice().sort((x,y)=>x-y)[a.length>>1];return JSON.stringify({off:med(T.off),on:med(T.on),T})}"""
def run(path, s, a):
    from alsong import alsong
    src = open(path, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, '..', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=16, glass='solid'))
        pg.evaluate('b=>__PX.play(b)', 16); pg.wait_for_timeout(2500)
        pg.evaluate('c=>{AudioLab.run(c)}', NBFEED); pg.wait_for_timeout(1500)
        if a.inpage: r = pg.evaluate('o=>AudioLab.run("("+o.f+")("+JSON.stringify(o.o)+")")', dict(f=INPAGE, o=dict(hz=a.hz, n=a.n, rounds=a.rounds, loop=LOOP.replace('clearInterval(window.__pmFeed);', ''))))
        else: r = pg.evaluate('o=>AudioLab.run("("+o.f+")("+JSON.stringify(o.o)+")")', dict(f=LOOP, o=dict(hz=a.hz, n=a.n)))
        b.close(); return json.loads(r)
ap = argparse.ArgumentParser(); ap.add_argument('old'); ap.add_argument('new'); ap.add_argument('--size', default='4k', help='4k, gate or both (inpage)'); ap.add_argument('--hz', type=float, default=240)
ap.add_argument('--n', type=int, default=960); ap.add_argument('--rounds', type=int, default=3); ap.add_argument('--inpage', action='store_true'); a = ap.parse_args()
R = {'old': [], 'new': []}
if a.inpage:
    for z in ([a.size] if a.size != 'both' else ['4k', 'gate']): print(z, a.hz, 'Hz lfMvFrame ms a frame, spectrum skip off/on, same page:', run(a.new, fb.SIZES[z], a), flush=True)
    sys.exit(0)
s = fb.SIZES[a.size]
for r in range(a.rounds):
    for k in (['old', 'new'] if r % 2 == 0 else ['new', 'old']):
        x = run(a.old if k == 'old' else a.new, s, a); R[k].append(x['perFrame']); print(r, k, json.dumps(x), flush=True)
print(a.size, a.hz, 'Hz lfMvFrame ms a frame (median):', {k: round(statistics.median(v), 4) for k, v in R.items()})
