#!/usr/bin/env python3
# for: task RSV
"""Task RSV: quitting with unsaved (also never-saved) songs asks nothing and stores everything; the next start brings the tabs back
   without the start screen; a session that does not fit localStorage comes back from the IndexedDB copy.
   python3 tools/ui-tests/taskRSV.py [index.html]"""
import sys, os, json, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
CHROME = os.environ.get('AL_CHROME', '/usr/bin/google-chrome')
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
# the start screen runs (not the webdriver shortcut), no splash
INIT = "if(!localStorage.getItem('audiolab-ws-test')){localStorage.setItem('audiolab-ws-test','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
QUOTA = "(()=>{const o=Storage.prototype.setItem;Storage.prototype.setItem=function(k,v){if(k==='audiolab-projects'&&sessionStorage.getItem('rsvq')){const e=new Error('full');e.name='QuotaExceededError';throw e}return o.apply(this,arguments)}})()"
ud = tempfile.mkdtemp(prefix='rsv')
with sync_playwright() as p:
    ctx = p.chromium.launch_persistent_context(ud, executable_path=CHROME, args=ARGS, viewport={'width': 1600, 'height': 1000})
    ctx.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    ctx.add_init_script(INIT); ctx.add_init_script(QUOTA)
    logs = []
    def openp():
        pg = ctx.new_page()
        pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
        pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version&&window.RSV_HOOKS", timeout=120000); pg.wait_for_timeout(2500)
        return pg
    pg = openp()
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    # a new, never-saved song with one track of our own
    R("(()=>{const id='p'+rid();const keep=S;S={bpm:133,loop:false,click:false,master:0,tracks:[],sections:[]};S.tracks.push(mkTrack('inst','saw','RSV lead'));const ns=S;S=keep;PJ.list.push({id,name:'Never saved',S:ns,dirty:true});switchProject(id);DIRTY_ON=true;changed(true);window.__id=id})()")
    pid = R("__id")
    ok(R("S.bpm") == 133 and R("curP().name") == 'Never saved', 'a never-saved song is open')
    R("UI.autosave=true")
    t0 = pg.evaluate("()=>performance.now()")
    q = pg.evaluate("()=>window.audiolabHost.quitCheck()")
    dt = pg.evaluate("()=>performance.now()") - t0
    ok(q is True, 'quitting returns at once with yes', q)
    ok(pg.evaluate("()=>{const d=document.getElementById('cdlg');return !d||d.hidden||getComputedStyle(d).display==='none'}"), 'no save question was shown')
    ok(dt < 4500, 'quit stores within the time limit', round(dt))
    st = json.loads(R("JSON.stringify(RSV_HOOKS.state())"))
    ok(st['saved'] and st['saved'] >= st['t'] and st['lsOk'], 'stored in localStorage and IndexedDB', st)
    R("void pfJAll().then(r=>{window.__jk=r.map(x=>x.key)})"); pg.wait_for_function("()=>window.__jk", timeout=10000); jk = pg.evaluate("()=>window.__jk")
    ok(('p:' + pid) in jk, 'the never-saved song has a journal version (autosave without a file)', jk)
    pg.close()
    # next start: the tabs come back, the never-saved song is the open one, no start screen
    pg = openp(); R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("curP().id") == pid and R("S.bpm") == 133 and R("S.tracks.some(t=>t.name==='RSV lead')"), 'the song is back as it was', R("curP().name"))
    ok(R("curP().dirty") == True, 'it is still marked unsaved')
    ok(R("RSV_HOOKS.state().back") >= 1 and not R("!!(WS&&WS.on)"), 'start screen skipped, straight into the song', R("JSON.stringify(RSV_HOOKS.state())"))
    # a session that does not fit localStorage: the IndexedDB copy wins at the next start
    pg.evaluate("()=>sessionStorage.setItem('rsvq','1')")
    R("(()=>{S.bpm=151;changed(false)})()"); pg.wait_for_timeout(300)
    pg.evaluate("()=>window.audiolabHost.quitCheck()")
    st = json.loads(R("JSON.stringify(RSV_HOOKS.state())"))
    ok(st['lsOk'] is False and st['saved'] >= st['t'], 'localStorage refused, IndexedDB kept it', st)
    ok(json.loads(pg.evaluate("()=>localStorage.getItem('audiolab-projects')"))['list'][-1]['S']['bpm'] != 151, 'localStorage holds the older copy (as a full storage would)')
    pg.close()
    pg = openp(); R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    ok(R("RSV_HOOKS.state().recovered") >= 1 and R("curP().id") == pid and R("S.bpm") == 151, 'the newer IndexedDB copy came back', R("JSON.stringify(RSV_HOOKS.state())") + ' bpm ' + str(R("S.bpm")))
    # the old question is still there behind the switch
    R("UI.rsvAsk=true")
    pg.evaluate("()=>{window.__q=window.audiolabHost.quitCheck()}"); pg.wait_for_timeout(500)
    ok(pg.evaluate("()=>{const d=document.getElementById('cdlg');return !!d&&!d.hidden&&/quitting/i.test(d.textContent)}"), 'UI.rsvAsk=true brings the quit question back')
    ok(not logs, 'no page errors', logs)
    ctx.close()
print('RSV:', 'FAIL ' + str(FAIL) if FAIL else 'all ok')
sys.exit(1 if FAIL else 0)
