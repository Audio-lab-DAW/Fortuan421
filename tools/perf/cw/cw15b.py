#!/usr/bin/env python3
"""Task CW, later.md row 15: a 4 s CPU profile while playing (frame_budget's setup, gate size, mixer and devices open); prints the
inclusive time of the glass functions (gleFeed, gleSync, glePh, dvgTick, glfRender, the engine's render) and the heaviest self times
under them. python3 tools/perf/cw/cw15b.py [--glass glass] [--names a,b] [index.html]"""
import sys, os, argparse, json, collections
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--size', default='gate'); ap.add_argument('--glass', default='glass')
    ap.add_argument('--names', default='gleFeed,gleSync,glePh,dvgTick,glfRender,render,glfTick,glfSync,dvgSync'); ap.add_argument('--secs', type=float, default=4)
    ap.add_argument('index', nargs='?', default=os.path.join(ROOT, 'index.html')); a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]; src = open(a.index, encoding='utf-8').read(); names = set(a.names.split(','))
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], **({'executable_path': os.environ['AL_CHROME']} if os.environ.get('AL_CHROME') else {}))
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, settings=False, bars=16, beat=0, glass=a.glass))
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
        cdp = cx.new_cdp_session(pg); cdp.send('Profiler.enable'); cdp.send('Profiler.setSamplingInterval', {'interval': 200}); cdp.send('Profiler.start')
        pg.wait_for_timeout(int(a.secs*1000)); prof = cdp.send('Profiler.stop')['profile']; b.close()
    nodes = {n['id']: n for n in prof['nodes']}; par = {}
    for n in prof['nodes']:
        for c in n.get('children', []): par[c] = n['id']
    dt = collections.Counter(); ts = prof['timeDeltas']
    for i, sid in enumerate(prof['samples'][:-1]): dt[sid] += ts[i+1]/1000.0
    incl = collections.Counter(); under = collections.defaultdict(collections.Counter)
    for sid, ms in dt.items():
        chain = []; x = sid
        while x is not None: chain.append(nodes[x]['callFrame']['functionName'] or '(anon)'); x = par.get(x)
        top = None
        for f in reversed(chain):
            if f in names: top = f; break
        seen = set()
        for f in chain:
            if f in names and f not in seen: incl[f] += ms; seen.add(f)
        if top: under[top][chain[0]] += ms
    S = a.secs
    print('inclusive ms a second while playing (glass %s):' % a.glass)
    for f, ms in incl.most_common(): print('  %-12s %6.1f   self under it: ' % (f, ms/S) + ' · '.join('%s %.1f' % (k, v/S) for k, v in under[f].most_common(6)))
if __name__ == '__main__': main()
