#!/usr/bin/env python3
"""Task PA: CPU time per frame of the browser's processes (renderer = the page, gpu = raster and compositing) while playing with follow,
A/B interleaved, canvas drawn by the (software) graphics process as on a Mac: python3 tools/perf/pa/pa_cpu.py old.html new.html [--size 4k] [--secs 8] [--rounds 2]
In the cloud the graphics process is SwiftShader on the CPU, so its CPU time stands for the graphics card's work on the Mac (raster, layers)."""
import sys, os, argparse, statistics, time
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
import psutil
ARGS = ['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist', '--enable-gpu-rasterization', '--enable-accelerated-2d-canvas']
def kids():
    out = {}
    for p in psutil.Process().children(recursive=True):
        try:
            cl = ' '.join(p.cmdline()); t = p.cpu_times(); k = 'gpu' if '--type=gpu-process' in cl else 'renderer' if '--type=renderer' in cl else 'browser' if 'chrom' in cl and '--type=' not in cl else 'other'
            out[p.pid] = (k, t.user + t.system)
        except Exception: pass
    return out
def run(path, s, secs, mixer):
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    src = open(path, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=ARGS)
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
        pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=mixer, devices=mixer, bars=16, beat=0, glass='solid'))
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(2500)
        pg.evaluate('()=>{window.__paF=0;(function f(){__paF++;requestAnimationFrame(f)})()}')
        k0 = kids(); f0 = pg.evaluate('__paF'); time.sleep(secs); f1 = pg.evaluate('__paF'); k1 = kids()
        b.close()
    fr = max(1, f1 - f0); o = {}
    for pid, (k, t) in k1.items():
        if pid in k0: o[k] = o.get(k, 0) + (t - k0[pid][1])
    return {k: v * 1000 / fr for k, v in o.items()}, fr / secs
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('a'); ap.add_argument('b'); ap.add_argument('--size', default='4k'); ap.add_argument('--secs', type=float, default=8)
    ap.add_argument('--rounds', type=int, default=2); ap.add_argument('--mixer', type=int, default=1); a = ap.parse_args()
    from frame_budget import SIZES
    s = SIZES[a.size]; R = {'a': [], 'b': []}
    for r in range(a.rounds):
        for k in ('a', 'b'):
            R[k].append(run(getattr(a, k), s, a.secs, bool(a.mixer)))
    for k in ('renderer', 'gpu'):
        va = statistics.median(x[0].get(k, 0) for x in R['a']); vb = statistics.median(x[0].get(k, 0) for x in R['b'])
        print('%-9s CPU ms a frame %7.2f -> %7.2f  (%+.0f %%)' % (k, va, vb, (vb - va) / va * 100 if va else 0))
    print('fps            %7.1f -> %7.1f' % (statistics.median(x[1] for x in R['a']), statistics.median(x[1] for x in R['b'])))
main()
