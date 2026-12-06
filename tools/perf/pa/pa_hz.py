#!/usr/bin/env python3
"""Task PA: frames at a given rate in page (frame0 called back to back with its clock stepped 1000/hz ms), playing with follow
(frame_budget's setup), A/B interleaved: script ms a frame for frame0 and named functions, and their calls. The cloud draws
about 10 frames a second, so a skip that only pays off at 240 Hz never shows there; this shows it.
python3 tools/perf/pa/pa_hz.py old.html new.html [--size 4k] [--hz 240] [--n 480] [--fns drawMap,drawArr] [--rounds 3]
PA_PRE=<js> runs before play (e.g. a far empty clip so the Map moves per frame as slowly as on a 240 Hz Mac with a short song)."""
import sys, os, argparse, statistics, json
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
LOOP = r"""o=>{const T={};for(const n of o.fns){const f=window[n]||eval(n);T[n]={ms:0,n:0};const w=function(){const a=performance.now();try{return f.apply(this,arguments)}finally{T[n].ms+=performance.now()-a;T[n].n++}};try{eval(n+'=w')}catch(e){window[n]=w}}
 let t=performance.now();const a=performance.now();for(let i=0;i<o.n;i++){t+=1000/o.hz;frame0(t)}const all=performance.now()-a;return JSON.stringify({all:all/o.n,T})}"""
def run(path, s, a):
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    src = open(path, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=0, glass='solid'))
        if os.environ.get('PA_PRE'): pg.evaluate('c=>AudioLab.run(c)', os.environ['PA_PRE'])
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(2500)
        r = pg.evaluate('o=>AudioLab.run("("+o.f+")("+JSON.stringify(o.o)+")")', dict(f=LOOP, o=dict(fns=a.fns.split(','), hz=a.hz, n=a.n)))
        b.close(); return json.loads(r)
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('old'); ap.add_argument('new'); ap.add_argument('--size', default='4k'); ap.add_argument('--fns', default='drawMap,drawArr')
    ap.add_argument('--hz', type=float, default=240); ap.add_argument('--n', type=int, default=480); ap.add_argument('--rounds', type=int, default=3); a = ap.parse_args()
    from frame_budget import SIZES
    acc = {k: [] for k in ('old', 'new')}
    for r in range(a.rounds):
        for k in ('old', 'new'): acc[k].append(run(getattr(a, k), SIZES[a.size], a))
    med = lambda L: statistics.median(L)
    print('frame0 (whole frame script) %.3f -> %.3f ms a frame' % (med([x['all'] for x in acc['old']]), med([x['all'] for x in acc['new']])))
    for f in a.fns.split(','):
        g = lambda k, q: med([x['T'][f][q] / a.n for x in acc[k]])
        print('%-10s %.3f -> %.3f ms a frame, %.2f -> %.2f calls a frame' % (f, g('old', 'ms'), g('new', 'ms'), g('old', 'n'), g('new', 'n')))
if __name__ == '__main__': main()
