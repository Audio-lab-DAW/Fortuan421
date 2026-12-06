#!/usr/bin/env python3
"""Task PA: in-page timing of named functions while playing with follow (frame_budget's setup), A/B interleaved:
median and mean ms a call.  python3 tools/perf/pa/pa_time.py old.html new.html [--size 4k] [--fns drawArr,dsA1Ruler] [--rounds 3]
PA_PRE=<js> runs in the page before play (task PA 5: a far empty clip makes the Map move as slowly a frame as at 240 Hz)."""
import sys, os, argparse, statistics
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
def run(path, s, fns, secs):
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    src = open(path, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] + os.environ.get('PA_ARGS', '').split())
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=0, glass='solid'))
        if os.environ.get('PA_PRE'): pg.evaluate('c=>AudioLab.run(c)', os.environ['PA_PRE'])  # e.g. a long song so the Map moves as slowly as at 240 Hz
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(2500)
        pg.evaluate('''fns=>AudioLab.run(`window.__pat={};for(const n of ${JSON.stringify(fns)}){const f=window[n]||eval(n);const T=__pat[n]=[];const w=function(){const a=performance.now();try{return f.apply(this,arguments)}finally{T.push(performance.now()-a)}};try{eval(n+'=w')}catch(e){window[n]=w}}`)''', fns)
        pg.wait_for_timeout(int(secs * 1000)); r = pg.evaluate('()=>AudioLab.run("window.__pat")'); b.close(); return r
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('old'); ap.add_argument('new'); ap.add_argument('--size', default='4k'); ap.add_argument('--fns', default='drawArr,dsA1Ruler')
    ap.add_argument('--rounds', type=int, default=3); ap.add_argument('--secs', type=float, default=8); a = ap.parse_args()
    from frame_budget import SIZES
    fns = a.fns.split(','); acc = {k: {f: [] for f in fns} for k in ('old', 'new')}
    for r in range(a.rounds):
        for k in ('old', 'new'):
            res = run(getattr(a, k), SIZES[a.size], fns, a.secs)
            for f in fns: acc[k][f] += res.get(f, [])
    for f in fns:
        o, n = acc['old'][f], acc['new'][f]
        if o and n: print('%-12s median %.3f -> %.3f ms  mean %.3f -> %.3f ms  (%d / %d calls)' % (f, statistics.median(o), statistics.median(n), statistics.mean(o), statistics.mean(n), len(o), len(n)))
if __name__ == '__main__': main()
