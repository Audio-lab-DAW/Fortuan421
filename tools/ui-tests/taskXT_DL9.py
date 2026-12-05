"""Task XT-DL9: customisations as one file. Fails when the file holds an audio device or a locked value, a round trip loses a value, a wrong or
newer or tampered file is read, or the Workshop has no Save/Open buttons.   python3 tools/ui-tests/taskXT_DL9.py [index.html]"""
# for: task XT-DL9 (lane H)
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('dl9')){sessionStorage.setItem('dl9','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    ok(R("typeof XT_HOOKS.customise==='object'"), 'hook present')
    ok(R("xtCfBuild().ui.keys===undefined"), 'a fresh app has nothing in the file')
    R("UI.keys={'transport.play':'Mod+P'};UI.dac='abc';UI.buf=2048;UI.scale=1.4;UI.xtSet={'scripts.maxChanges':5};UI.tips=false")
    f = R("xtCfBuild()")
    ok(f['audiolab'] == 'customisations' and f['version'] == 1, 'file header')
    ok(f['ui'].get('keys') == {'transport.play': 'Mod+P'}, 'shortcuts are in the file')
    ok('dac' not in f['ui'] and 'buf' not in f['ui'] and 'scale' not in f['ui'], 'audio device, buffer and interface size are never in it')
    ok('xtSet' not in f['ui'], 'a locked Workshop value is not in it')
    ok(f['ui'].get('tips') is False, 'a plain setting is in it')
    t = json.dumps(f)
    r = R("(()=>{const r=xtCfRead(%s);return{e:r.errs,w:r.warns,ui:r.ui,c:r.count}})()" % json.dumps(t))
    ok(not r['e'] and r['ui'] == f['ui'], 'round trip keeps every value', json.dumps(r['c']))
    ok(r['c']['keys'] == 1 and r['c']['sets'] >= 1, 'counts', json.dumps(r['c']))
    g = dict(f); g['ui'] = dict(f['ui'], dac='x', buf=64, nope=1)
    r = R("(()=>{const r=xtCfRead(%s);return{e:r.errs,ui:r.ui,w:r.warns}})()" % json.dumps(json.dumps(g)))
    ok('dac' not in r['ui'] and 'buf' not in r['ui'] and 'nope' not in r['ui'], 'a file cannot bring a device, a buffer or an unknown value in', json.dumps(r['w']))
    g = dict(f); g['ui'] = dict(f['ui'], xtSet={'scripts.maxChanges': 5, 'mixer.nothing': 3})
    r = R("(()=>{const r=xtCfRead(%s);return r.ui.xtSet||null})()" % json.dumps(json.dumps(g)))
    ok(r == {'mixer.nothing': 3}, 'a locked Workshop value is dropped, an unknown id kept', json.dumps(r))
    ok(R("xtCfRead('not json').errs.length")==1, 'broken text is refused')
    ok(R("xtCfRead(JSON.stringify({audiolab:'theme',version:1,ui:{}})).errs.length")==1, 'another file kind is refused')
    ok(R("xtCfRead(JSON.stringify({audiolab:'customisations',version:2,ui:{}})).errs.length")==1, 'a newer file is refused')
    r = R("(async()=>{const o=await XT_HOOKS.share.seal(xtCfBuild());const v1=(await XT_HOOKS.share.verify(o)).sum;o.ui.tips=true;return[v1,(await XT_HOOKS.share.verify(o)).sum]})()")
    ok(r == ['ok', 'bad'], 'sealed file verifies, an edited one does not', json.dumps(r))
    # the buttons
    R("xtChgOpen()"); pg.wait_for_timeout(500)
    ok(pg.locator('.xtchg [data-xcf="save"]').count() == 1 and pg.locator('.xtchg [data-xcf="open"]').count() == 1, 'Save and Open buttons in What is changed')
    ok(R("SCM.has('customise.save')&&SCM.has('customise.open')"), 'commands registered')
    ok(not errs, 'no page errors', str(errs[:2]))
    b.close()
print(N[1], '/', N[0]); sys.exit(0 if N[0] == N[1] else 1)
