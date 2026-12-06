#!/usr/bin/env python3
"""Task PA 7 (from pa6_hz.py; the song clock is stepped too (play.t0 moved against the audio clock) so both copies travel the same; adds --mode lead|edge|center|stay and --tiles):  full arrangement draws a frame at a given rate in page (pa_hz.py's loop: frame0 back to back, its clock stepped
1000/hz ms, so the display clock and the follow move as on a 240 Hz screen), A/B interleaved: full draws (drawArr without
phOnly) a frame, how many of them moved the view, script ms a frame of drawArr and frame0.
python3 tools/perf/pa/pa7_hz.py old.html new.html [--mode edge] [--tiles] [--size 4k] [--hz 240] [--n 480] [--rounds 3]"""
import sys, os, argparse, statistics, json
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
LOOP = r"""o=>{UI.follow=true;UI.followMode=o.mode;if(o.tiles&&typeof UVT==='object')UVT.on=true;{const vis=arrW/V.ppb;if(o.mode==='edge'){V.x=Math.max(0,curDisp()-vis*.85);clampV()}}{let t0=performance.now();const e0=ctx.currentTime,p0=play.t0;for(let i=0;i<120;i++){t0+=1000/o.hz;play.t0=p0+(ctx.currentTime-e0)-i/o.hz;frame0(t0)}}const T={ms:0,full:0,ph:0,vx:0};const f=drawArr;let lx=V.x;drawArr=function(ph){const a=performance.now();try{return f.apply(this,arguments)}finally{T.ms+=performance.now()-a;if(ph)T.ph++;else{T.full++;if(V.x!==lx)T.vx++;lx=V.x}}};
 let t=performance.now();const a=performance.now(),x0=V.x;const e0=ctx.currentTime,p0=play.t0;for(let i=0;i<o.n;i++){t+=1000/o.hz;play.t0=p0+(ctx.currentTime-e0)-i/o.hz;frame0(t)}T.all=performance.now()-a;T.dx=(V.x-x0)*V.ppb*(window.devicePixelRatio||1)*ZOOM;T.dbg=[play.on,UI.follow,UI.followMode,curDisp(),V.x,arrW/V.ppb,PAFX.chase];drawArr=f;return JSON.stringify(T)}"""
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
        pg.evaluate('b=>__PX.play(b)', a.beat); pg.wait_for_timeout(2500)
        r = pg.evaluate('o=>AudioLab.run("("+o.f+")("+JSON.stringify(o.o)+")")', dict(f=LOOP, o=dict(hz=a.hz, n=a.n, mode=a.mode, tiles=a.tiles)))
        b.close(); return json.loads(r)
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('old'); ap.add_argument('new'); ap.add_argument('--size', default='4k')
    ap.add_argument('--mode', default='edge'); ap.add_argument('--beat', type=float, default=96); ap.add_argument('--tiles', action='store_true'); ap.add_argument('--hz', type=float, default=240); ap.add_argument('--n', type=int, default=480); ap.add_argument('--rounds', type=int, default=3); a = ap.parse_args()
    from frame_budget import SIZES
    acc = {k: [] for k in ('old', 'new')}
    for r in range(a.rounds):
        for k in ('old', 'new'): acc[k].append(run(getattr(a, k), SIZES[a.size], a))
    m = lambda k, q, d=1: statistics.median([x[q] / d for x in acc[k]])
    print('raw', json.dumps(acc))
    print('frame0 (whole frame script) %.3f -> %.3f ms a frame' % (m('old', 'all', a.n), m('new', 'all', a.n)))
    print('drawArr %.3f -> %.3f ms a frame' % (m('old', 'ms', a.n), m('new', 'ms', a.n)))
    print('full draws %.3f -> %.3f a frame (view moved in %.0f -> %.0f of them); view travel %.0f -> %.0f device px' % (m('old', 'full', a.n), m('new', 'full', a.n), m('old', 'vx'), m('new', 'vx'), m('old', 'dx'), m('new', 'dx')))
    pp = lambda k, q: statistics.median([x[q] * 100 / max(1, abs(x['dx'])) for x in acc[k]])
    print('per 100 device px of travel: full draws %.1f -> %.1f, drawArr %.1f -> %.1f ms, frame0 %.1f -> %.1f ms' % (pp('old', 'full'), pp('new', 'full'), pp('old', 'ms'), pp('new', 'ms'), pp('old', 'all'), pp('new', 'all')))
if __name__ == '__main__': main()
