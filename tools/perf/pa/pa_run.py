#!/usr/bin/env python3
"""Task PA: load index.html (playing, as the harness sets it up) and run JS: python3 tools/perf/pa/pa_run.py [--index f] [--size 4k] [--play 1] [--pre JS] [--shot out.png] [--wait ms] JS...
Each JS argument is evaluated (SLEEP:ms waits, SHOT:file takes a screenshot) in order (an expression; its JSON result is printed). --pre is added to the page source just before </body>."""
import sys, os, argparse, json
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--index', default=os.path.join(ROOT, 'index.html')); ap.add_argument('--size', default='4k')
    ap.add_argument('--play', type=int, default=1); ap.add_argument('--shot', default=''); ap.add_argument('--wait', type=int, default=2500)
    ap.add_argument('--theme', default=''); ap.add_argument('--glass', default='solid'); ap.add_argument('--mixer', type=int, default=1); ap.add_argument('--devices', type=int, default=1); ap.add_argument('js', nargs='*')
    a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]; src = open(a.index, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
        pg = cx.new_page(); pg.on('pageerror', lambda e: print('page error:', str(e)[:300]))
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=bool(a.mixer), devices=bool(a.devices), bars=16, beat=0, glass=a.glass))
        if a.theme: pg.evaluate('t=>{tmApply(t)}', a.theme); pg.wait_for_timeout(500)
        if a.play: pg.evaluate('b=>__PX.play(b)', 0)
        pg.wait_for_timeout(a.wait)
        for j in a.js:
            if j.startswith('SLEEP:'): pg.wait_for_timeout(int(j[6:])); continue
            if j.startswith('SHOT:'): pg.screenshot(path=j[5:]); continue
            try: pg.evaluate('c=>{AudioLab.run(c)}', 'window.__r=(()=>{try{return ' + j + '}catch(e){return String(e)}})()'); o=json.dumps(pg.evaluate('()=>window.__r')); print(o if os.environ.get('PA_FULL') else o[:4000])
            except Exception as e: print('error:', str(e)[:400])
        if a.shot: pg.screenshot(path=a.shot)
        b.close()
main()
