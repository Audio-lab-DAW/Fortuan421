#!/usr/bin/env python3
"""Task PM 3d bench: layouts and style recalcs a frame while playing (CDP Performance metrics), old vs new interleaved.
  python3 tools/perf/pm/pm3d_bench.py OLD NEW [--size 4k|gate] [--rounds 2] [--secs 10]
Forced layouts show as more than one layout a frame."""
import sys, os, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
def one(pw, idx, a):
    from alsong import alsong
    s = fb.SIZES[a.size]; src = open(idx, encoding='utf-8').read()
    b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
    try:
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
        pg = cx.new_page(); pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, '..', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=16, glass=False))
        pg.evaluate('b=>__PX.play(b)', 16); pg.wait_for_timeout(2500)
        cdp = cx.new_cdp_session(pg); cdp.send('Performance.enable')
        m = lambda: {x['name']: x['value'] for x in cdp.send('Performance.getMetrics')['metrics']}
        pg.evaluate("()=>{window.__pf=0;const f=()=>{window.__pf++;requestAnimationFrame(f)};requestAnimationFrame(f)}")
        m0 = m(); pg.wait_for_timeout(int(a.secs * 1000)); m1 = m(); fr = pg.evaluate("window.__pf")
        d = {k: m1[k] - m0[k] for k in ('LayoutCount', 'RecalcStyleCount', 'LayoutDuration', 'RecalcStyleDuration')}
        return fr, d
    finally: b.close()
ap = argparse.ArgumentParser(); ap.add_argument('old'); ap.add_argument('new'); ap.add_argument('--size', default='4k')
ap.add_argument('--rounds', type=int, default=2); ap.add_argument('--secs', type=float, default=10); a = ap.parse_args()
R = {'old': [], 'new': []}
with sync_playwright() as pw:
    for r in range(a.rounds):
        for k in (('old', 'new') if r % 2 == 0 else ('new', 'old')):
            fr, d = one(pw, getattr(a, k), a)
            row = (d['LayoutCount'] / fr, d['RecalcStyleCount'] / fr, d['LayoutDuration'] * 1000 / fr, d['RecalcStyleDuration'] * 1000 / fr)
            R[k].append(row); print('round', r, k, '%d frames  layouts/frame %.2f  styles/frame %.2f  layout ms/frame %.3f  style ms/frame %.3f' % ((fr,) + row), flush=True)
for k in ('old', 'new'):
    n = len(R[k]); print(a.size, k, 'mean: layouts/frame %.2f  styles/frame %.2f  layout ms/frame %.3f  style ms/frame %.3f' % tuple(sum(x[i] for x in R[k]) / n for i in range(4)))
