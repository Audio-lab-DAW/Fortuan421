"""Task XT-DL10: the Workshop command console. Fails when the console is missing, does not log a command run by any door, runs a command by id, refuses an unknown or gesture id, or Clear does nothing.   python3 tools/ui-tests/taskXT_DL10.py [index.html]"""
# for: task XT-DL10 (lane H)
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('dl10')){sessionStorage.setItem('dl10','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
TABS=('chg','ctl','mc','mk')
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    ok(R("typeof XT_HOOKS.console==='object'"), 'hook present')
    R("xtWsOpen()"); pg.wait_for_timeout(300)
    ok(R("!!document.querySelector('#xtWs .xtcn')"), 'console strip in the Workshop')
    ok(R("(()=>{const e=document.querySelector('#xtWs .xtcn');const r=e.getBoundingClientRect(),w=document.querySelector('#xtWs .xtwb').getBoundingClientRect();return r.bottom<=w.bottom+1&&r.height>20})()"), 'strip sits at the foot')
    R("XT_CMD_LOG.length=0;runCommand('transport.tapTempo','test')"); pg.wait_for_timeout(200)
    ok(R("document.querySelectorAll('#xtWs .xtcnr').length")==1, 'a command run by the one door is listed')
    ok('transport.tapTempo' in R("document.querySelector('#xtWs .xtcnr').textContent") or 'tapTempo' in R("document.querySelector('#xtWs .xtcnr').textContent"), 'its id is shown')
    inp = pg.locator('#xtWs .xtcni'); inp.fill('transport.capture'); inp.press('Enter'); pg.wait_for_timeout(200)
    ok(R("XT_CMD_LOG.some(e=>e.src==='console'&&e.ok)"), 'the box runs a command by id')
    ok(R("document.querySelectorAll('#xtWs .xtcnr').length")==2, 'and it is listed')
    inp.fill('no.such.thing'); inp.press('Enter'); pg.wait_for_timeout(200)
    ok('No command' in R("document.querySelector('#xtWs .xtcnm').textContent"), 'an unknown id says so')
    ok(R("document.querySelectorAll('#xtWs .xtcnr.bad').length")==1, 'the failed run is marked')
    R("xtCnNote({id:'play'},'key')"); pg.wait_for_timeout(100)
    ok(R("XT_CMD_LOG[XT_CMD_LOG.length-1].src==='key'"), 'a key run is noted')
    pg.click('#xtWs .xtcnt'); pg.wait_for_timeout(100)
    ok(not pg.locator('#xtWs .xtcnl').is_visible(), 'the list can be hidden')
    pg.click('#xtWs .xtcnt'); pg.wait_for_timeout(100)
    pg.click('#xtWs .xtcnc'); pg.wait_for_timeout(100)
    ok(R("XT_CMD_LOG.length")==0 and R("!!document.querySelector('#xtWs .xtcne')"), 'Clear empties it')
    for t in TABS:
        R("xtChgTab('%s')" % t if t=='chg' else {'ctl':"xtCtlOpen()",'mc':"xtMcOpen()",'mk':"xtMkOpen('theme')"}[t]); pg.wait_for_timeout(150)
        ok(R("document.querySelector('#xtWs .xtcn').getBoundingClientRect().height>20"), 'console still shown on tab '+t)
    ok(not errs, 'no page errors', str(errs[:2]))
    b.close()
print('%d/%d' % (N[1], N[0]))
sys.exit(0 if not FAIL else 1)
