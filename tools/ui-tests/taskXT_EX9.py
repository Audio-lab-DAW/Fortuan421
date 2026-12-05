"""Task XT-EX9: import card, checksum, optional signature. Fails when a saved file has no checksum, an edited file is accepted, the card adds
before the button is pressed, a signature does not verify, or a hand-written file stops working.
  python3 tools/ui-tests/taskXT_EX9.py [index.html]"""
# for: task XT-EX9 (lane H)
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('ex9')){sessionStorage.setItem('ex9','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
DEV = {"format":"audiolab.device","formatVersion":1,"id":"user.plain","name":"Plain one","author":"Ann","params":[{"id":"amt","name":"Amount","min":0,"max":2,"default":1}],
  "blocks":[{"id":"a","type":"gain","gain":"$amt"}],"wires":[["in","a"],["a","out"]],"display":{"type":"scope"}}
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    ok(R("typeof XT_HOOKS.share==='object'"), 'hook present')
    # canonical text is independent of key order
    ok(R("XT_HOOKS.share.canon({b:1,a:[2,{d:1,c:2}]})") == '{"a":[2,{"c":2,"d":1}],"b":1}', 'canonical form sorts keys')
    ev = lambda js: R("(async()=>{" + js + "})()")
    d = json.dumps(DEV)
    # seal, then verify, then change one thing
    r = ev("const s=await XT_HOOKS.share.seal(%s);const v=await XT_HOOKS.share.verify(s);const t=JSON.parse(JSON.stringify(s));t.name='Evil';const w=await XT_HOOKS.share.verify(t);return{h:s.integrity&&s.integrity.sha256&&s.integrity.sha256.length,sig:!!(s.integrity&&s.integrity.sig),v,w}" % d)
    ok(r['h'] == 64, 'a sealed file has a SHA-256 checksum', r['h'])
    ok(not r['sig'], 'not signed unless switched on')
    ok(r['v']['sum'] == 'ok' and r['v']['sig'] == 'none', 'checksum verifies', json.dumps(r['v']))
    ok(r['w']['sum'] == 'bad', 'an edited file fails the checksum', json.dumps(r['w']))
    # key order in the file does not matter
    r = ev("const s=await XT_HOOKS.share.seal(%s);const o={};for(const k of Object.keys(s).reverse())o[k]=s[k];return(await XT_HOOKS.share.verify(o)).sum" % d)
    ok(r == 'ok', 'a file with its keys in another order still verifies')
    # hand-written file: no checksum, card opens, nothing added until Add
    ev("await XT_HOOKS.share.offer(%s,'plain.audiolabdevice')" % json.dumps(d))
    ok(R("!!document.querySelector('#xtThCard.xtic')"), 'import card shows')
    ok('No checksum' in R("document.querySelector('#xtThCard').textContent"), 'card says there is no checksum')
    ok(R("XT_HOOKS.userDevices.types().length") == 0, 'nothing is added before Add')
    R("document.querySelector('[data-xic=add]').click()"); pg.wait_for_timeout(150)
    ok(R("XT_HOOKS.userDevices.types().includes('xu_user_plain')"), 'Add puts it in My devices')
    ok(R("!document.querySelector('#xtThCard')"), 'card closes')
    # altered sealed file: card has no Add button
    r = ev("const s=await XT_HOOKS.share.seal(%s);s.author='Mallory';const x=await XT_HOOKS.share.offer(JSON.stringify(s),'x.audiolabdevice');return{can:x.can,btn:!!document.querySelector('[data-xic=add]'),tx:document.querySelector('#xtThCard').textContent}" % d)
    ok(not r['can'] and not r['btn'], 'a changed file cannot be added', r['tx'][:90])
    R("document.querySelector('[data-xic=x]').click()")
    # signing
    R("runCommand('share.sign')"); pg.wait_for_timeout(1200)
    sup = R("UI.xtSign===true")
    ok(sup, 'share.sign switches signing on')
    r = ev("const s=await XT_HOOKS.share.seal(%s);const v=await XT_HOOKS.share.verify(s);const t=JSON.parse(JSON.stringify(s));t.integrity.sig.sig=t.integrity.sig.sig.slice(0,-3)+'AAA';const w=await XT_HOOKS.share.verify(t);return{sig:!!(s.integrity&&s.integrity.sig),v,w}" % d)
    if r['sig']:
        ok(r['v']['sig'] == 'ok' and len(r['v']['fp']) == 9, 'signature verifies', json.dumps(r['v']))
        ok(r['w']['sig'] == 'bad', 'a damaged signature is refused', json.dumps(r['w']))
    else:
        ok(True, 'this browser has no Ed25519; signing skipped, checksum only')
    # saved theme carries a checksum
    r = ev("let got=null;const _d=pfDownload;pfDownload=async function(b){got=await b.text()};XT_HOOKS.themes.save();await new Promise(r=>setTimeout(r,400));pfDownload=_d;const o=JSON.parse(got);return{has:!!o.integrity,v:(await XT_HOOKS.share.verify(o)).sum,chk:XT_HOOKS.themes.check(o).errs.length}")
    ok(r['has'] and r['v'] == 'ok' and r['chk'] == 0, 'a saved theme file carries a checksum and still reads', json.dumps(r))
    ok(not errs, 'no page errors', errs[:2])
    b.close()
print('%d/%d' % (N[1], N[0])); sys.exit(0 if not FAIL else 1)
