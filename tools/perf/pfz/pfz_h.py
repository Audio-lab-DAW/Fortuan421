"""Task PFZ: shared helpers of the headless measurements (Playwright + system Chrome). open_app(pw, index.html) -> browser, page, errors."""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
def open_app(pw, idx, w=2194, h=1139, size='normal', ui=None):
    src = open(idx, encoding='utf-8').read()
    b = pw.chromium.launch(executable_path='/usr/bin/google-chrome', headless=True,
        args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
    cx = b.new_context(viewport={'width': w, 'height': h}, device_scale_factor=1.0)
    pg = cx.new_page(); errs = []; pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/', timeout=180000); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(6000)
    if ui: run(pg, 'Object.assign(UI,' + ui + ');__R(1)')
    if size: run(pg, "(async()=>{for(const m of document.querySelectorAll('.modal,#ws,#wsStart'))if(!m.hidden)m.hidden=true;await BMK_HOOKS.open('%s');__R(S.tracks.length)})().catch(e=>__R('ERR '+e))" % size); pg.wait_for_timeout(4000)
    return b, pg, errs
def run(pg, code):
    return pg.evaluate('c=>new Promise(r=>{window.__R=r;AudioLab.run(c)})', code)
