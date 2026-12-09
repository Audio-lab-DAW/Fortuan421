#!/usr/bin/env python3
"""Task CW, later.md row 15: a 3 s Chromium trace while playing (frame_budget's setup, gate size, mixer and devices open), summed per
event name on the page's main thread and the compositor/raster threads, to see where the 'style/layout/paint after the scripts' goes.
  python3 tools/perf/cw/cw15c.py [--glass glass|solid] [index.html]"""
import sys, os, argparse, json, collections
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--size', default='gate'); ap.add_argument('--glass', default='glass'); ap.add_argument('--secs', type=float, default=3)
    ap.add_argument('index', nargs='?', default=os.path.join(ROOT, 'index.html')); a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]; src = open(a.index, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], **({'executable_path': os.environ['AL_CHROME']} if os.environ.get('AL_CHROME') else {}))
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, settings=False, bars=16, beat=0, glass=a.glass))
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
        b.start_tracing(page=pg, categories=['devtools.timeline', 'disabled-by-default-devtools.timeline', 'blink', 'cc', 'gpu', 'viz', 'toplevel'])
        pg.wait_for_timeout(int(a.secs*1000)); data = b.stop_tracing(); b.close()
    ev = json.loads(data)['traceEvents']; tn = {}
    for e in ev:
        if e.get('ph') == 'M' and e.get('name') == 'thread_name': tn[(e['pid'], e['tid'])] = e['args']['name']
    tot = collections.defaultdict(collections.Counter)
    for e in ev:
        if e.get('ph') == 'X' and 'dur' in e:
            t = tn.get((e['pid'], e['tid']), '?')
            tot[t][e['name']] += e['dur']/1000.0
    S = a.secs
    for t in sorted(tot, key=lambda t: -max(tot[t].values())):
        top = tot[t].most_common(12)
        if top[0][1]/S < 20: continue
        print('%s:' % t); print('   ' + ' · '.join('%s %.0f' % (k, v/S) for k, v in top))
    print('(ms a second, inclusive; nested events overlap)')
if __name__ == '__main__': main()
