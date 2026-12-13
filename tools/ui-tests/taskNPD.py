# for: task NPD
"""Task NPD: New project window. Double-click any template creates the project at once; Enter creates; Create stays;
every built-in template starts with no clips and no notes.   python3 tools/ui-tests/taskNPD.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
HERE = os.path.dirname(os.path.abspath(__file__))
IDX = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'index.html'))
SRC = open(IDX, encoding='utf-8').read()
N = [0, 0]
def ck(n, ok, info=''):
    N[0] += 1
    if ok: N[1] += 1
    print('  ok  ' if ok else '  FAIL', n, info if not ok else '')
with sync_playwright() as p:
    b = p.chromium.launch(executable_path=os.environ.get('CHROME_BIN') or None, args=['--autoplay-policy=no-user-gesture-required'])
    ctx = b.new_context(viewport={'width': 1254, 'height': 651})
    ctx.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.endswith('/') else r.fulfill(status=404, body='')))
    pg = ctx.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=120000)
    pg.wait_for_timeout(2500)
    J = lambda c: json.loads(pg.evaluate('c=>AudioLab.run(c)', 'JSON.stringify(' + c + ')'))
    pg.evaluate("AudioLab.run('wsClose&&wsClose();0')")
    keys = J('ETPL.ORD')
    # every template is empty: no clips, no notes, no sections content other than markers
    for k in keys:
        r = J("(()=>{const o=S,N=etMake('%s',{});const c=N.tracks.reduce((a,t)=>a+(t.clips||[]).length+(t.lanes||[]).length,0);return{c,n:N.tracks.length}})()" % k)
        ck('template %s is empty (%d tracks)' % (k, r['n']), r['c'] == 0 and r['n'] > 0, r)
    def opened():
        pg.evaluate("AudioLab.run('npOpen();0')"); pg.wait_for_selector('#np:not([hidden])')
    for k in keys:
        n0 = J('PJ.list.length')
        opened()
        pg.dblclick('#npTpl [data-t="et:%s"]' % k)
        pg.wait_for_function("()=>AudioLab.run('PJ.list.length')>%d" % n0, timeout=8000)
        pg.wait_for_timeout(500)
        st = J("({h:document.getElementById('np').hidden,cl:S.tracks.reduce((a,t)=>a+t.clips.length,0),n:S.tracks.length,len:PJ.list.length})")
        ck('double-click %s creates at once' % k, st['h'] and st['cl'] == 0 and st['n'] > 1, st)
        pg.evaluate("AudioLab.run('switchProject(PJ.list[0].id);PJ.list.length=1;0')")
    # Empty tile
    n0 = J('PJ.list.length'); opened(); pg.dblclick('#npTpl [data-t="empty"]')
    pg.wait_for_function("()=>AudioLab.run('PJ.list.length')>%d" % n0, timeout=8000)
    ck('double-click Empty creates', J("document.getElementById('np').hidden"))
    # Enter in the name field
    n1 = J('PJ.list.length'); opened(); pg.click('#npName'); pg.keyboard.press('Enter')
    pg.wait_for_function("()=>AudioLab.run('PJ.list.length')>%d" % n1, timeout=8000)
    ck('Enter in the name field creates', J("document.getElementById('np').hidden"))
    # single click only selects; Create button still works
    n2 = J('PJ.list.length'); opened(); pg.click('#npTpl [data-t="et:band"]'); pg.wait_for_timeout(300)
    ck('single click does not create', J('PJ.list.length') == n2 and not J("document.getElementById('np').hidden"))
    pg.click('#npGo'); pg.wait_for_function("()=>AudioLab.run('PJ.list.length')>%d" % n2, timeout=8000)
    ck('Create button still creates', J("document.getElementById('np').hidden"))
    # Enter on the Cancel button must not create
    n3 = J('PJ.list.length'); opened(); pg.focus('#npCancel'); pg.keyboard.press('Enter'); pg.wait_for_timeout(600)
    ck('Enter on Cancel does not create', J('PJ.list.length') == n3)
    ck('no page errors', not errs, errs)
print('%d/%d' % (N[1], N[0])); sys.exit(0 if N[0] == N[1] else 1)
