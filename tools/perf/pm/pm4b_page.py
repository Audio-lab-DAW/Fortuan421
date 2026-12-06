#!/usr/bin/env python3
"""Task PM 4b: in the page (the harness's setup: Fractals playing, mixer and devices open) with a stand-in 421Thalamus feeding
the meters (pm_prof.py's --nb feed), time spent in nbMSpec + nbTpSpec a FRAME and a call, old vs new interleaved.
  python3 tools/perf/pm/pm4b_page.py OLD.html NEW.html [--size 4k|gate] [--secs 8] [--rounds 2]"""
import sys, os, argparse, statistics as stt
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '..'))
import frame_budget as fb
from playwright.sync_api import sync_playwright
src_prof = open(os.path.join(HERE, 'pm_prof.py'), encoding='utf-8').read()
NBFEED = src_prof.split('NBFEED = """', 1)[1].split('"""', 1)[0]
WRAP = """(()=>{const C=window.__pm4b={ms:0,n:0,fr:0};const w=f=>function(){const a=performance.now();try{return f.apply(this,arguments)}finally{C.ms+=performance.now()-a;C.n++}};
 nbMSpec=w(nbMSpec);nbTpSpec=w(nbTpSpec);const r=t=>{C.fr++;requestAnimationFrame(r)};requestAnimationFrame(r);return 1})()"""
def run(pw, idx, a):
    from alsong import alsong
    s = fb.SIZES[a.size]; src = open(idx, encoding='utf-8').read()
    b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
    try:
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
        pg = cx.new_page(); pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, '..', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=16, glass='solid'))
        pg.evaluate('b=>__PX.play(b)', 16); pg.wait_for_timeout(2500)
        pg.evaluate('c=>{AudioLab.run(c)}', NBFEED); pg.wait_for_timeout(1500)
        pg.evaluate('c=>{AudioLab.run(c)}', WRAP); pg.wait_for_timeout(int(a.secs * 1000))
        return pg.evaluate("c=>AudioLab.run(c)", "JSON.parse(JSON.stringify(window.__pm4b))")
    finally: b.close()
ap = argparse.ArgumentParser(); ap.add_argument('old'); ap.add_argument('new'); ap.add_argument('--size', default='4k')
ap.add_argument('--secs', type=float, default=8); ap.add_argument('--rounds', type=int, default=2); a = ap.parse_args()
R = {'old': [], 'new': []}
with sync_playwright() as pw:
    for r in range(a.rounds):
        for tag in (('old', 'new') if r % 2 == 0 else ('new', 'old')):
            c = run(pw, a.old if tag == 'old' else a.new, a); fr = max(1, c['fr'])
            R[tag].append((c['ms'] / fr, c['ms'] / max(1, c['n']), c['n'] / fr))
            print('round', r, tag, '%.3f ms a frame, %.3f ms a call, %.2f calls a frame (%d frames)' % (R[tag][-1] + (fr,)), flush=True)
m = {k: [stt.mean(x[i] for x in v) for i in range(3)] for k, v in R.items()}
print('%s: spectra of the engine samples: old %.3f -> new %.3f ms a frame; %.3f -> %.3f ms a call' % (a.size, m['old'][0], m['new'][0], m['old'][1], m['new'][1]))
