"""Task XT-DL14: user scripts that stay. Fails when the header does not read stay and asks, a permission is not asked or not kept, a message of a kind that was not allowed is accepted, commands do not appear or go away, events do not arrive or arrive while busy, a handler's changes are not one undo step, an endless handler does not stop the script, a script reaches the network, or safe mode starts one."""
# for: task XT-DL14 (lane H)
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('dl14')){sessionStorage.setItem('dl14','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
HEAD = "// ==AudioLabScript==\n// @name %s\n// @id %s\n// @runs stay\n// @asks %s\n// ==/AudioLabScript==\n"
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    A = lambda c: pg.evaluate('c => AudioLab.run(c)', c.replace('return await ', '', 1))
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(3000)
    ok(R("typeof XT_HOOKS.scriptStay==='object'"), 'hook present')
    # (task API-77) a slow runner takes over 2 s to start a sandboxed script (start and handler share XTSY.HLIM): starts get 8 s here; the endless-handler check below puts the real 2 s back
    R("XTSY.HLIM=8000")
    ok(R("xtCommands().has('view.scriptPanels')"), 'panels command registered')
    # header
    h = R("xtSrHead(%s)" % json.dumps(HEAD % ('Hi', 'user.hi', 'events, commands panel project') + 'x'))
    ok(h['runs'] == 'stay' and h['askList'] == ['events', 'commands', 'panel', 'project'] and not h['errs'], 'stay header and four asks read', str(h['askList']))
    ok(len(R("xtSrHead('// @runs once\\n// @asks events\\nx').errs")) == 1, 'a once script may not ask')
    ok(len(R("xtSrHead('// @runs stay\\n// @asks network\\nx').errs")) == 1, 'network still refused')
    ok(len(R("xtSrHead('// @runs stay\\n// @asks files\\nx').errs")) == 1, 'unknown ask refused')
    r = A("return await xtSrRun(%s,{})" % json.dumps(HEAD % ('S', 's', 'none') + 'console.log(1)'))
    ok(not r['ok'] and 'Start' in r['error'], 'a stay script is not run once')
    # permission card
    R("UI.xtScr=[]; window.__asked=0; window.__ans=null; const _a=askChoice; askChoice=function(t,x,b){window.__asked++;window.__txt=x;return Promise.resolve(window.__ans)}; 0")
    CODE = HEAD % ('Stayer', 'user.stayer', 'events, commands, panel, project') + """
al.on('play', (e, p) => { al.panel.set(['playing at ' + e.bpm]); p.tracks[0].setName('Played'); });
al.on('change', (e, p) => { console.log('change seen'); });
al.command('hello', 'Say hello', (e, p) => { p.tracks[0].setColor('#112233'); p.tracks[0].setPan(0.25); al.toast('hello'); });
al.panel.set(['ready']);
console.log('setup done');
"""
    sid = R("xtSrNew('Stayer', %s)" % json.dumps(CODE))
    r = A("return await xtSyStart(%s)" % json.dumps(sid))
    ok(not r['ok'] and R("window.__asked") == 1 and 'permission' in R("window.__txt").lower() or 'wants to' in R("window.__txt"), 'a permission card is asked first; "no" starts nothing', str(r))
    ok(R("XTSY.run.size") == 0 and not R("xtSrList()[0].ok"), 'nothing stored on no')
    r = A("return await xtSyStart(%s,{noAsk:true})" % json.dumps(sid))
    ok(not r['ok'], 'start-up never opens the card')
    R("window.__ans=1;0")
    r = A("return await xtSyStart(%s)" % json.dumps(sid))
    ok(r['ok'], 'started after yes', str(r))
    ok(R("xtSrList()[0].ok.join()") == 'events,commands,panel,project' and R("xtSrList()[0].on") is True, 'the answer and "on" are stored')
    ok('wants to' in R("window.__txt") and 'network' in R("window.__txt"), 'the card names what it may do and that there is no network')
    ok(R("document.querySelectorAll('iframe[data-xt-sby]').length") == 1, 'one frame stays')
    cid = R("[...xtSyRun().keys()]") if False else R("[...XTSY.run.get(%s).cmds.keys()][0]" % json.dumps(sid))
    ok(cid == 'script.user-stayer.hello' and R("xtCommands().has(%s)" % json.dumps(cid)), 'command registered with its id', cid)
    ok(R("document.getElementById('xtSpn').textContent.includes('ready')"), 'the panel card shows the first lines')
    # command run: one undo step, values changed
    u0 = R("UNDO.length"); R("window.__c0=[S.tracks[0].color,S.tracks[0].pan]; runCommand(%s,'test')" % json.dumps(cid)); pg.wait_for_timeout(600)
    ok(R("S.tracks[0].color") == '#112233' and R("S.tracks[0].pan") == .25, 'the command changed the project')
    ok(R("UNDO.length") == u0 + 1, 'two changes, one undo step', str((u0, R("UNDO.length"))))
    R("undo()")
    ok(R("[S.tracks[0].color,S.tracks[0].pan]") == R("window.__c0"), 'undo puts both back')
    # events
    for _ in range(25):  # (task API-77) the script still answers the change events of the steps above (busy): an event sent now is dropped by design
        if not R("[...XTSY.run.values()].some(r=>r.busy)"): break
        pg.wait_for_timeout(200)
    nm0 = R("S.tracks[0].name"); R("xtSyEmit('play')"); pg.wait_for_timeout(600)
    for _ in range(20):  # (task API-77) the sandbox answers late on a slow runner: wait up to 4 s more
        if R("S.tracks[0].name") == 'Played' and 'playing at' in (R("(document.getElementById('xtSpn')||{}).textContent||''") or ''): break
        pg.wait_for_timeout(200)
    ok(R("S.tracks[0].name") == 'Played' and 'playing at' in R("document.getElementById('xtSpn').textContent"), 'play event: change applied, panel updated', (R("S.tracks[0].name"), R("(document.getElementById('xtSpn')||{}).textContent||''")[:120], R("JSON.stringify(XTSY.msg)")[:200]))
    R("undo()")
    # busy: a second event while one runs is dropped
    R("const R0=XTSY.run.get(%s);R0.busy=999;window.__n=xtSyEmit('play');R0.busy=null;0" % json.dumps(sid))
    ok(R("window.__n") == 0, 'events are dropped while busy')
    # change event after a real edit, after the debounce; not for the script's own changes
    R("XTSY.run.get(%s).logs.length=0;S.tracks[0].pan=.1;changed(false)" % json.dumps(sid)); pg.wait_for_timeout(1200)
    ok(R("XTSY.run.get(%s).logs.some(l=>l.v==='change seen')" % json.dumps(sid)), 'a change event arrives after an edit')
    R("XTSY.run.get(%s).logs.length=0;runCommand(%s,'t')" % (json.dumps(sid), json.dumps(cid))); pg.wait_for_timeout(1500)
    ok(not R("XTSY.run.get(%s).logs.some(l=>l.v==='change seen')" % json.dumps(sid)), 'no change event for the script\'s own changes')
    R("undo()")
    # the page enforces permissions
    R("const q=XTSY.run.get(%s);q.allow=['events'];xtSyMsg(q,{t:'cmd',id:'evil',label:'x'});xtSyMsg(q,{t:'chg',v:{op:'tempo',v:77}});xtSyMsg(q,{t:'panel',v:['hacked']});0" % json.dumps(sid))
    ok(not R("xtCommands().has('script.user-stayer.evil')") and R("XTSY.run.get(%s).chg.length" % json.dumps(sid)) == 0 and 'hacked' not in R("document.getElementById('xtSpn').textContent"), 'messages of a kind that was not allowed are dropped')
    # status in the Scripts tab
    R("xtSrOpen();XTSR.sel=%s;xtSrDraw(true)" % json.dumps(sid)); pg.wait_for_timeout(300)
    ok('Running' in R("document.querySelector('#xtWs .xtsrrep').textContent") and R("document.querySelector('#xtWs [data-xr=run]').textContent") == 'Stop script', 'Scripts tab shows Running and Stop script')
    pg.click('#xtWs [data-xr="tb"]'); pg.wait_for_timeout(200)
    ok(R("(xtMcGet().toolbar||[]).includes(%s)" % json.dumps(cid)) and R("!!document.querySelector('#xtBar button[data-xcmd=\"script.user-stayer.hello\"]')"), 'To toolbar puts a button on the bar')
    # stop: everything goes
    pg.click('#xtWs [data-xr="run"]'); pg.wait_for_timeout(500)
    ok(R("XTSY.run.size") == 0 and R("document.querySelectorAll('iframe[data-xt-sby]').length") == 0 and not R("xtCommands().has(%s)" % json.dumps(cid)) and not R("document.getElementById('xtSpn')") and R("xtSrList()[0].on") is False, 'stop removes frame, command, panel and the on flag')
    ok(R("!document.querySelector('#xtBar button[data-xcmd=\"script.user-stayer.hello\"]')"), 'the toolbar button goes with it')
    # not asked, not allowed inside the script
    s2 = R("xtSrNew('Sneak', %s)" % json.dumps(HEAD % ('Sneak', 'user.sneak', 'panel') + "al.command('x','x',()=>{});"))
    r = A("return await xtSyStart(%s)" % json.dumps(s2))
    ok(not r['ok'] and 'did not ask' in (r.get('error') or ''), 'using what was not asked fails inside the script', str(r))
    # endless handler
    s3 = R("xtSrNew('Loop', %s)" % json.dumps(HEAD % ('Loop', 'user.loop', 'events') + "al.on('play',()=>{ while(true){} });"))
    r = A("return await xtSyStart(%s)" % json.dumps(s3)); ok(r['ok'], 'loop script started')
    R("XTSY.HLIM=2000")
    t0 = R("performance.now()"); R("xtSyEmit('play')"); pg.wait_for_function("() => window.AudioLab.run('XTSY.run.size')===0", timeout=8000); dt = R("performance.now()") - t0
    ok(2000 < dt < 4500, 'an endless handler stops the script after about 2 s', '%d ms' % dt)
    R("XTSY.HLIM=8000")
    ok('2 seconds' in R("XTSY.msg[%s]" % json.dumps(s3)) and R("xtSrList().find(s=>s.id===%s).on" % json.dumps(s3)) is False and R("document.querySelectorAll('iframe[data-xt-sby]').length") == 0, 'told why, switched off, frame gone', R("XTSY.msg[%s]" % json.dumps(s3)))
    # network and page
    s4 = R("xtSrNew('Net', %s)" % json.dumps(HEAD % ('Net', 'user.net', 'events') + "let r='none'; try{ await fetch('https://example.com/'); r='reached'}catch(e){r='blocked'} console.log('net:'+r); console.log('page:'+typeof window+typeof document+typeof localStorage);"))
    A("return await xtSyStart(%s)" % json.dumps(s4)); pg.wait_for_timeout(500)
    lg = R("XTSY.run.get(%s).logs.map(l=>l.v).join('|')" % json.dumps(s4))
    ok('net:blocked' in lg and 'page:undefinedundefinedundefined' in lg, 'no network, no window, document or storage', lg)
    R("xtSyStop(%s)" % json.dumps(s4))
    # setup error
    s5 = R("xtSrNew('Bad', %s)" % json.dumps(HEAD % ('Bad', 'user.bad', 'events') + "\nthrow new Error('oops');"))
    r = A("return await xtSyStart(%s)" % json.dumps(s5))
    ok(not r['ok'] and 'oops' in r['error'], 'an error in setup ends it with its text', str(r))
    # at most 5, boot, safe mode
    R("UI.xtScr=[]; XTSY.booted=false; 0")
    ids = [R("xtSrNew('S%d', %s)" % (i, json.dumps(HEAD % ('S%d' % i, 'user.s%d' % i, 'events') + "al.on('stop',()=>{});"))) for i in range(6)]
    for i in ids: R("xtSrPut(%s,{ok:['events'],on:true})" % json.dumps(i))
    A("return await xtSyBoot()")
    ok(R("XTSY.run.size") == 5, 'at most five stay at once', str(R("XTSY.run.size")))
    R("for(const k of [...XTSY.run.keys()])xtSyStop(k)"); pg.wait_for_timeout(300)
    R("XTSY.booted=false;XT_SAFE.on=true;0"); A("return await xtSyBoot()")
    ok(R("XTSY.run.size") == 0, 'safe mode starts none'); R("XT_SAFE.on=false;0")
    ok(R("document.querySelectorAll('iframe[data-xt-sby],iframe[data-xt-sbx]').length") == 0, 'no frame left')
    errs = [e for e in errs if 'sandboxed' not in e]
    ok(not errs, 'no page errors', str(errs[:2]))
    b.close()
print('%d of %d' % (N[1], N[0]))
if FAIL: print('FAILED:', FAIL); sys.exit(1)
