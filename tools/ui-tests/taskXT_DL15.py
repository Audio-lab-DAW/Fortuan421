"""Task XT-DL15: Assistant tools write_rules, write_macro, write_script (cards with Accept).
  python3 tools/ui-tests/taskXT_DL15.py [index.html]"""
# for: task XT-DL15 (lane H)
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('dl15')){sessionStorage.setItem('dl15','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    names = R("AITOOLS.map(t=>t.name).join()")
    ok(all(n in names for n in ['write_rules', 'write_macro', 'write_script']), 'three tools listed')
    ok(R("AITOOLS.every(t=>t.inputSchema&&typeof AIT[t.name]==='function')"), 'every tool has a function')
    ok(R("AISYS().includes('write_rules')"), 'system text names them')
    R("aiOpen(true)"); R("AI.msgs.push({r:'u',t:'x'},{r:'a',t:'',acts:[]})")
    f = R("AIT.write_rules({find:'metro'})"); ok('metro' in f.lower(), 'find lists control ids', f[:60])
    cid = f.split('  ')[0].strip()
    cf = R("AIT.write_macro({find:'play'})"); ok('play' in cf.lower(), 'find lists command ids', cf[:50])
    # rules: a bad id is refused, nothing shown
    try:
        R("AIT.write_rules({text:JSON.stringify({audiolab:'ui-rules',version:1,layouts:{all:[{id:'no.such.thing',hide:true}]}})})"); ok(False, 'bad id refused')
    except Exception as e: ok('no control' in str(e) or 'do not read' in str(e), 'bad id refused')
    ok(R("XTAW.list.size")==0, 'nothing proposed by a refused call')
    r0 = R("JSON.stringify(UI.xtRules||null)")
    r = R("AIT.write_rules({text:JSON.stringify({audiolab:'ui-rules',version:1,layouts:{all:[{id:%s,hide:true}]}})})" % json.dumps(cid)); ok('Accept' in r, 'rules proposal made', r[:60])
    ok(R("JSON.stringify(UI.xtRules||null)")==r0, 'rules unchanged before Accept')
    pg.wait_for_timeout(300); ok(pg.locator('#aip .xtaw').count()==1, 'card shown in the chat')
    pg.locator('#aip .xtaw button[data-xtaw=ok]').click(); pg.wait_for_timeout(200)
    ok(R("JSON.stringify(UI.xtRules||{}).includes(%s)" % json.dumps(cid)), 'clicking Accept writes the rule')
    pg.locator('#aip .xtaw button[data-xtaw=undo]').click(); pg.wait_for_timeout(200)
    ok(R("JSON.stringify(UI.xtRules||null)")==r0, 'clicking Undo restores')
    pid = R("[...XTAW.list.keys()].pop()")
    # macro
    try: R("AIT.write_macro({name:'Bad',steps:['nope.nothing']})"); ok(False, 'bad step refused')
    except Exception as e: ok('not a command' in str(e), 'bad step refused')
    r = R("AIT.write_macro({name:'Dl15 test',steps:['transport.play']})"); ok('Accept' in r, 'macro proposal', r[:50])
    ok(R("!(xtMcGet().macros||{})['dl15-test']"), 'no macro before Accept')
    pid = R("[...XTAW.list.keys()].pop()")
    R("XTAW.list.get(%d).apply()" % pid); ok(R("!!(xtMcGet().macros||{})['dl15-test']"), 'Accept adds the macro')
    R("XTAW.list.get(%d).undo()" % pid); ok(R("!(xtMcGet().macros||{})['dl15-test']"), 'Undo removes the macro')
    # script
    try: R("AIT.write_script({text:'al.x()'})"); ok(False, 'no header refused')
    except Exception as e: ok('header' in str(e), 'no header refused')
    try: R("AIT.write_script({text:'// ==AudioLabScript==\\n// @name N\\n// @runs once\\n// @asks net\\n// ==/AudioLabScript==\\n1'})"); ok(False, 'net refused')
    except Exception as e: ok('network' in str(e), 'net refused')
    sc = "// ==AudioLabScript==\\n// @name Dl15 s\\n// @api 0.1\\n// @runs once\\n// ==/AudioLabScript==\\nal.log('hi');"
    n0 = R("xtSrList().length")
    r = R("AIT.write_script({text:\"%s\"})" % sc); ok('Accept' in r, 'script proposal', r[:50])
    ok(R("xtSrList().length")==n0, 'no script before Accept')
    pid = R("[...XTAW.list.keys()].pop()")
    R("XTAW.list.get(%d).apply()" % pid); ok(R("xtSrList().length")==n0+1, 'Accept adds the script, not run')
    R("XTAW.list.get(%d).undo()" % pid); ok(R("xtSrList().length")==n0, 'Undo removes the script')
    ok(not errs, 'no page errors', str(errs)[:200])
    print(N[1], '/', N[0]); b.close()
sys.exit(0 if not FAIL else 1)
