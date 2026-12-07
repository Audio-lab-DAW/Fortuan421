#!/usr/bin/env python3
"""Task API row 24 tool (7 Dec 2026): who makes garbage while playing? Same setup as style_trace.py (gate size, playing), then
CDP HeapProfiler sampling with the collected objects kept (includeObjectsCollectedByMinorGC/MajorGC), so short-lived garbage
counts. Prints the functions that allocated most, KB over the window (self, with index.html line).

  python3 tools/perf/api/heap.py [--index other.html] [--secs 16] [--size gate] [--glass solid] [--idle] [--top 30]

Compare before and after on the same runner; numbers are the cloud's."""
import sys, os, argparse, collections
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--index', default=os.path.join(ROOT, 'index.html'))
    ap.add_argument('--size', default='gate'); ap.add_argument('--glass', default='solid'); ap.add_argument('--secs', type=float, default=16)
    ap.add_argument('--idle', action='store_true'); ap.add_argument('--top', type=int, default=30); a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]; src = open(a.index, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], **({'executable_path': os.environ['AL_CHROME']} if os.environ.get('AL_CHROME') else {}))
        try:
            cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
            pg = cx.new_page()
            pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
            pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
            pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
            pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, settings=False, bars=16, beat=0, glass=a.glass))
            pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
            if a.idle: pg.evaluate('__PX.stop()'); pg.wait_for_timeout(6000)
            cdp = cx.new_cdp_session(pg); cdp.send('HeapProfiler.enable')
            cdp.send('HeapProfiler.startSampling', {'samplingInterval': 4096, 'includeObjectsCollectedByMinorGC': True, 'includeObjectsCollectedByMajorGC': True})
            pg.wait_for_timeout(int(a.secs * 1000))
            prof = cdp.send('HeapProfiler.stopSampling')['profile']
        finally:
            b.close()
    tot = collections.Counter()
    def walk(n):
        f = n['callFrame']; tot['%s:%s' % (f.get('functionName') or '(anon)', f.get('lineNumber', -1) + 1)] += n.get('selfSize', 0)
        for c in n.get('children', []): walk(c)
    walk(prof['head']); all_ = sum(tot.values())
    print('allocated %.0f KB in %.0f s (%.0f KB a second)' % (all_ / 1024, a.secs, all_ / 1024 / a.secs))
    for k, v in tot.most_common(a.top): print('%9.0f KB  %s' % (v / 1024, k))

if __name__ == '__main__': main()
