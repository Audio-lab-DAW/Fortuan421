"""Task XT-DL11: CSS snippets. Fails when the Snippets tab is missing, a rule is not scoped and made important, @import / url() / position:fixed / @font-face get through, a snippet changes the page only while on, one that hides Play stays on, safe mode applies it, or the file export leaves it out.   python3 tools/ui-tests/taskXT_DL11.py [index.html]"""
# for: task XT-DL11 (lane H)
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('dl11')){sessionStorage.setItem('dl11','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    ok(R("typeof XT_HOOKS.snippets==='object'"), 'hook present')
    ok(R("xtCommands().has('view.snippetsTab')"), 'command registered')
    # cleaning
    c = R("xtSnClean('.al-strip .mxn{font-size:13px;color:red} :root{--tm-accent:#f90} @import url(x.css); @font-face{font-family:a;src:url(a.woff)} .a{position:fixed;top:0} .b{background:url(http://x/y.png);color:blue} @media (min-width:600px){.c{color:green}}')")
    css = c['css']
    ok('body .mx .mxn{font-size:13px !important;color:red !important}' in css, 'rule scoped to body, part name mapped, declarations important', css[:120])
    ok('body{--tm-accent:#f90 !important}' in css, ':root rewritten to body')
    ok('@import' not in css and '@font-face' not in css and 'url(' not in css and 'fixed' not in css, 'import, font-face, url and fixed left out')
    ok('color:blue !important' in css, 'the safe part of a rule with a url stays')
    ok('@media (min-width:600px){body .c{color:green !important}}' in css, 'media rule kept and scoped', css[-80:])
    ok(len(c['left']) >= 4, 'left-out list names them', str(c['left'][:5]))
    ok(R("xtSnClean('[al=\"transport.metronome\"]{outline:1px solid red}').css.includes('[data-al=\"transport.metronome\"]')"), '[al="id"] reaches the control id')
    # apply
    R("UI.xtCss=[]; xtSnNew('t1','body .mxn{color:red}')"); id = R("xtSnList()[0].id")
    ok(R("!document.getElementById('xtSnSt')"), 'no stylesheet while no snippet is on')
    R("xtSnPut('%s',{css:'#bClick{--xs:37}',on:true})" % id)
    ok(R("getComputedStyle(document.querySelector('#bClick')).getPropertyValue('--xs')")=='37', 'a snippet that is on changes the page')
    R("xtSnPut('%s',{on:false})" % id)
    ok(R("getComputedStyle(document.querySelector('#bClick')).getPropertyValue('--xs')")!='37' and R("!document.getElementById('xtSnSt')"), 'off puts it back, stylesheet removed', R("getComputedStyle(document.querySelector('#bClick')).getPropertyValue('--xs')+' '+!!document.getElementById('xtSnSt')"))
    # guard: hiding Play
    R("xtSnPut('%s',{css:'#bPlay{display:none}',on:true})" % id)
    ok(R("xtSnList()[0].on")==False and 'Play' in R("xtSnList()[0].why"), 'a snippet that hides Play is switched off with a sentence', R("xtSnList()[0].why"))
    ok(R("getComputedStyle(document.querySelector('#bPlay')).display")!='none', 'Play is visible again')
    print(R("JSON.stringify(xtSnProt().map(x=>[x[0],x[2](x[1])]))"))
    R("xtSnPut('%s',{css:'#bStop{width:1px;min-width:1px;overflow:hidden;padding:0}',on:true})" % id)
    ok(R("xtSnList()[0].on")==False, 'a snippet that shrinks Stop under 4 px is switched off', R("JSON.stringify(xtSnList()[0])+JSON.stringify(document.querySelector('#bStop').getBoundingClientRect())"))
    # workshop tab
    R("xtSnPut('%s',{css:'#bClick{--xs:37}',on:true})" % id); R("xtSnOpen()"); pg.wait_for_timeout(300)
    ok(R("!!document.querySelector('#xtWs .xtsn')") and pg.locator('#xtWs .xtsn').is_visible(), 'Snippets tab is shown')
    ok(R("document.querySelectorAll('#xtWs .xtsc').length")==1, 'the snippet is listed')
    pg.fill('#xtWs .xtsnta', '@import url(a.css);\n#bClick{--xs:52}'); pg.wait_for_timeout(100)
    ok('@import' in R("document.querySelector('#xtWs .xtsnrep').textContent"), 'the report names what is left out while typing')
    pg.click('#xtWs [data-xs=save]'); pg.wait_for_timeout(200)
    ok(R("getComputedStyle(document.querySelector('#bClick')).getPropertyValue('--xs')")=='52', 'Save uses the new text')
    pg.click('#xtWs .xtsnsw'); pg.wait_for_timeout(100)
    ok(R("xtSnList()[0].on")==False, 'the switch turns it off')
    pg.select_option('#xtWs .xtsnex', '0'); pg.wait_for_timeout(100)
    ok(R("xtSnList().length")==2 and R("xtSnList()[1].on")==False, 'an example is added, switched off')
    R("xtChgTab('mc')"); pg.wait_for_timeout(100)
    ok(not pg.locator('#xtWs .xtsn').is_visible(), 'another tab hides it')
    # file
    R("xtSnPut('%s',{css:'#bClick{--xs:37}',on:true})" % id)
    ok(R("JSON.stringify(xtCfBuild().ui.xtCss||[])").count('bClick')==1, 'the one-file export carries snippets')
    ok(not errs, 'no page errors', str(errs[:2]))
    # safe mode
    ok(R("XT_SAFE.K.includes('xtCss')"), 'safe mode sets it aside')
    b.close()
print('%d/%d' % (N[1], N[0]))
sys.exit(0 if not FAIL else 1)
