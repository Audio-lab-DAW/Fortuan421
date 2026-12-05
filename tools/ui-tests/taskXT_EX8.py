"""Task XT-EX8: Assistant tools make_theme, make_device, edit_device.
  python3 tools/ui-tests/taskXT_EX8.py [index.html]"""
# for: task XT-EX8 (lane H)
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('ex8')){sessionStorage.setItem('ex8','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    names = R("AITOOLS.map(t=>t.name).join()")
    ok(all(n in names for n in ['make_theme', 'make_device', 'edit_device']), 'three tools listed', names[-40:])
    ok(R("AITOOLS.every(t=>t.inputSchema&&typeof AIT[t.name]==='function')"), 'every tool has a schema and a function')
    ok(R("AISYS().includes('make_theme')"), 'system text names the tools')
    n0 = R("xtThList().length"); d0 = R("(typeof xtuList==='function'?xtuList().length:-1)")
    # theme
    th = R("JSON.stringify(Object.assign(xtThLook(),{name:'Sea glass'}))")
    r = R("AIT.make_theme({text:%s})" % json.dumps(th)); ok('Sea glass' in r and 'Nothing is added' in r, 'make_theme reports ready', r[:70])
    ok(pg.locator('#xtWs .xtmk').is_visible(), 'the Make tab opened')
    ok('Sea glass' in pg.locator('#xtWs .xtmkta').input_value(), 'text is in the box')
    ok(R("xtThList().length")==n0, 'nothing was added to My themes')
    # bad theme is refused and the box is untouched
    box = pg.locator('#xtWs .xtmkta').input_value()
    e = R("(()=>{try{AIT.make_theme({text:'{\"format\":\"nope\"}'});return 'no error'}catch(e){return e.message}})()")
    ok('does not accept' in e and 'Nothing was written' in e, 'a bad theme is refused with the problems', e[:80])
    ok(pg.locator('#xtWs .xtmkta').input_value()==box, 'box unchanged after a refusal')
    # script
    sc = R("XTMK.START.script")
    r = R("AIT.make_device({kind:'script',text:%s})" % json.dumps(sc)); ok('Script' in r and 'Test run' in r, 'make_device script ready', r[:70])
    ok(pg.locator('#xtWs .xtmkt [aria-selected="true"]').get_attribute('data-xk')=='script', 'script tab selected')
    r = R("AIT.edit_device({kind:'script',find:'= 12 dB',replace:'= 9 dB'})"); ok('Edited script' in r, 'edit_device changes one place', r[:60])
    ok('= 9 dB' in pg.locator('#xtWs .xtmkta').input_value(), 'the box shows the change')
    e = R("(()=>{try{AIT.edit_device({kind:'script',find:'nowhere-text',replace:'x'});return 'no error'}catch(e){return e.message}})()"); ok('not in the' in e, 'missing find is an error', e[:60])
    e = R("(()=>{try{AIT.edit_device({kind:'script',find:'out',replace:'ut'});return 'no error'}catch(e){return e.message}})()"); ok('occurs' in e, 'several matches need all', e[:60])
    e = R("(()=>{try{AIT.edit_device({kind:'script',find:'sample:',replace:'sample: fetch(in0);'});return 'no error'}catch(e){return e.message}})()"); ok('does not accept' in e, 'an edit the checker refuses is not written')
    ok('fetch' not in pg.locator('#xtWs .xtmkta').input_value(), 'box has no fetch')
    r = R("AIT.edit_device({kind:'script'})"); ok(r.startswith('Current script text') and '= 9 dB' in r, 'no find reads the draft')
    ok(R("(UI.xtMk.scriptPrev||'').includes('= 12 dB')"), 'the previous draft is kept')
    # device file
    dv = R("JSON.stringify(XTU_STARTER)")
    r = R("AIT.make_device({kind:'device',text:%s})" % json.dumps(dv)); ok('Device' in r and 'Add to My devices' in r, 'make_device device ready', r[:70])
    ok(R("(typeof xtuList==='function'?xtuList().length:-1)")==d0, 'no device was added')
    e = R("(()=>{try{AIT.make_device({kind:'theme',text:'x'});return 'no error'}catch(e){return e.message}})()"); ok('kind must be' in e, 'kind theme refused in make_device')
    # offline rule
    r = R("aiLocal('make a purple theme')"); ok('Purple look' in r, 'offline rule makes a purple theme', r[:60])
    ok('Purple look' in pg.locator('#xtWs .xtmkta').input_value() or R("xtMkGet('theme')||''").find('Purple look') > 0, 'purple text in the theme draft')
    r = R("aiLocal('make a theme')"); ok('Say a colour' in r, 'no colour asks for one')
    r = R("aiLocal('add a riser at bar 9')"); ok('riser' in r.lower(), 'other rules still work', r[:50])
    ok(not errs, 'no page errors', str(errs[:2]))
    b.close()
print('%d/%d' % (N[1], N[0]))
if FAIL: print('FAILED:', FAIL); sys.exit(1)
