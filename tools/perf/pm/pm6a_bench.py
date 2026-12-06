#!/usr/bin/env python3
"""Task PM 6a: the Map strip (lfMvFrame) at 240 Hz in page while a stand-in 421Thalamus plays and the web engine rests (task PW),
blocks with pm6aSame off (UI.pm6a=false, = before) and on, interleaved in one page; drawing is unchanged, so no raster
readback (it only adds noise). The web engine is put to rest as task PW does while 421Thalamus plays (pwcWhy held at '' for the run:
in the cloud the devices panel's Compressor keeps it awake). Also prints why the web engine runs or rests (pwcWhy), PM6A's counters and whether off/on draw the
same pixels.  python3 tools/perf/pm/pm6a_bench.py [index.html] [--size 4k|gate|both] [--n 960] [--rounds 3]"""
import sys, os, argparse, json
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
_pp = open(os.path.join(HERE, 'pm_prof.py'), encoding='utf-8').read(); NBFEED = _pp[_pp.index('NBFEED = """') + 12:_pp.index('"""', _pp.index('NBFEED = """') + 12)]
NBFEED = NBFEED.replace('setInterval(', 'window.__pmFeed=setInterval(', 1)
BENCH = r"""o=>{clearInterval(window.__pmFeed);const lines=[];let g=0;for(let k=0;k<64;k++){let b='';for(let i=0;i<800;i++,g++){const t=g/48000,l=Math.round((.3*Math.sin(2*Math.PI*110*t)+.2*Math.sin(2*Math.PI*1234.5*t))*32767),r=Math.round(.25*Math.sin(2*Math.PI*220*t)*32767);b+=String.fromCharCode(l&255,(l>>8)&255,r&255,(r>>8)&255)}lines.push({s:btoa(b),m:[.5,.45,.2,.18,.6],sr:48000,playing:true})}
 const cvs=[...document.querySelectorAll('#lfMv .anzb canvas')];
 const loop=()=>{let t=performance.now(),sk=0,lt=t,ms=0;for(let i=0;i<o.n;i++){t+=1000/240;if(i%4===0)nbMIn(lines[(i>>2)%64]);if((sk^=1))continue;const dt=Math.min(.1,(t-lt)/1000);lt=t;const a=performance.now();lfMvFrame(LFMV.ov,t,dt);ms+=performance.now()-a}return ms/o.n};
 const w0=pwcWhy;pwcWhy=()=>'';try{pwcRest()}catch(e){}const T={off:[],on:[]};for(let i=0;i<3;i++)loop();const s0=PM6A.same,r0=PM6A.reads;for(let r=0;r<o.rounds*2;r++){const k=(r%4===0||r%4===3)?'off':'on';UI.pm6a=k==='on'?undefined:false;T[k].push(loop())}UI.pm6a=undefined;const real=PM6A.d?PM6A.d[1].call(ctx):'',rest=PWZ.on;pwcWhy=w0;
 const med=a=>a.slice().sort((x,y)=>x-y)[a.length>>1];let why='';try{why=w0()}catch(e){why='err '+e}
 return JSON.stringify({off:+med(T.off).toFixed(4),on:+med(T.on).toFixed(4),T,same:PM6A.same-s0,reads:PM6A.reads-r0,why,rest,real,src:LFMV.ov.src.join(',')})}"""
def run(path, s, a):
    from alsong import alsong
    src = open(path, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, '..', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=a.devices, bars=16, beat=16, glass='solid'))
        pg.evaluate('c=>{AudioLab.run(c)}', NBFEED); pg.wait_for_timeout(1500)
        pg.evaluate('b=>__PX.play(b)', 16); pg.wait_for_timeout(int(a.wait * 1000))
        r = pg.evaluate('o=>AudioLab.run("("+o.f+")("+JSON.stringify(o.o)+")")', dict(f=BENCH, o=dict(n=a.n, rounds=a.rounds)))
        b.close(); return json.loads(r)
ap = argparse.ArgumentParser(); ap.add_argument('index', nargs='?', default='index.html'); ap.add_argument('--size', default='4k'); ap.add_argument('--n', type=int, default=960)
ap.add_argument('--rounds', type=int, default=3); ap.add_argument('--wait', type=float, default=6); ap.add_argument('--devices', action='store_true', help='devices panel open (a Compressor display keeps the web engine awake)'); a = ap.parse_args()
for z in ([a.size] if a.size != 'both' else ['4k', 'gate']): print(z, '240 Hz lfMvFrame ms a frame, pm6a off/on, same page:', json.dumps(run(a.index, fb.SIZES[z], a)), flush=True)
