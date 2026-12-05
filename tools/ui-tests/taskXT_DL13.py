"""Task XT-DL13: user scripts, run once. Fails when the Scripts tab is missing, a script's changes are not checked, the good ones are not one undo step, a bad one is applied, Check only changes something, the header's limits are ignored, or a script reaches the page or the network."""
# for: task XT-DL13 (lane H)
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('dl13')){sessionStorage.setItem('dl13','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    A = lambda c: pg.evaluate('c => AudioLab.run(c)', c.replace('return await ','',1))
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    ok(R("typeof XT_HOOKS.scriptRun==='object'"), 'hook present')
    ok(R("xtCommands().has('view.scriptsTab')"), 'command registered')
    # header
    h = R("xtSrHead('// ==AudioLabScript==\\n// @name  Hello  \\n// @runs  once   // or: at start\\n// @asks none\\n// ==/AudioLabScript==\\nx')")
    ok(h['name'] == 'Hello' and h['runs'] == 'once' and not h['errs'], 'header read, trailing comment cut', str(h))
    ok(len(R("xtSrHead('// @runs at start\\nx').errs")) == 1, '@runs at start refused with a sentence')
    ok(len(R("xtSrHead('// @asks network x.org\\nx').errs")) == 1, '@asks network refused')
    ok(len(R("xtSrHead('// @api 2.0\\nx').errs")) == 1, 'a newer API refused')
    # data
    R("S.tracks.length||0")
    d = R("(()=>{const d=xtSrData();return {n:d.project.tracks.length,t:d.project.tempo,ok:d.project.tracks.every(t=>typeof t.volume==='number'&&Array.isArray(t.clips)&&Array.isArray(t.devices))}})()")
    ok(d['n'] > 0 and d['ok'], 'project copy has tracks with volume, clips and devices', str(d))
    # run: good changes are one undo step
    before = R("({u:UNDO.length,vol:S.tracks[0].vol,pan:S.tracks[0].pan,name:S.tracks[0].name,bpm:S.bpm})")
    code = "const t=al.project.tracks[0]; t.setPan(0.5); t.setVolume(-6); t.setName('Renamed'); al.project.setTempo(133); t.setColor('#112233'); t.setMuted(true); console.log('hi', 3);"
    r = A("return await xtSrRun(%s,{})" % json.dumps(code))
    ok(r['ok'] and r['applied'] == 6 and not r['refused'], 'six good changes applied', str({k: r[k] for k in ('ok','applied','error')}))
    after = R("({u:UNDO.length,vol:S.tracks[0].vol,pan:S.tracks[0].pan,name:S.tracks[0].name,bpm:S.bpm,mute:S.tracks[0].mute,col:S.tracks[0].color})")
    ok(after['u'] == before['u'] + 1, 'one undo step', str((before['u'], after['u'])))
    ok(abs(after['vol'] - 10 ** (-6 / 20)) < 1e-9 and after['pan'] == .5 and after['name'] == 'Renamed' and after['bpm'] == 133 and after['mute'] and after['col'] == '#112233', 'values changed as asked', str(after))
    ok(any(l['v'] == 'hi 3' for l in r['logs']), 'console line arrived')
    R("undo()")
    back = R("({vol:S.tracks[0].vol,pan:S.tracks[0].pan,name:S.tracks[0].name,bpm:S.bpm})")
    ok(back == {'vol': before['vol'], 'pan': before['pan'], 'name': before['name'], 'bpm': before['bpm']}, 'one undo puts everything back', str(back))
    # refused changes
    bad = "const t=al.project.tracks[0]; t.setVolume(40); t.setPan(3); t.setColor('red'); t.setName(''); al.project.setTempo(5); t.setMuted('yes'); t.setPan(-0.25);"
    u0 = R("UNDO.length")
    r = A("return await xtSrRun(%s,{})" % json.dumps(bad))
    ok(r['applied'] == 1 and len(r['refused']) == 6 and all(x['why'] for x in r['refused']), 'six refused with reasons, one good change applied', str(r['refused'][:2]))
    ok(R("S.tracks[0].pan") == -.25 and R("S.bpm") == before['bpm'], 'refused values untouched')
    R("undo()")
    # a change that touches nothing real: undo count unchanged
    u1 = R("UNDO.length")
    r = A("return await xtSrRun('al.project.tracks[0].setVolume(99)',{})")
    ok(r['applied'] == 0 and R("UNDO.length") == u1, 'nothing applied means no undo step')
    # check only
    pg.wait_for_timeout(800); snap = R("JSON.stringify(S)")
    u2 = R("UNDO.length")
    r = A("return await xtSrRun('al.project.tracks[0].setName(\"Dry\"); al.project.setTempo(100)',{dry:true})")
    s2 = R("JSON.stringify(S)")
    if s2 != snap: print('DIFF', [ (i, snap[i-30:i+60], s2[i-30:i+60]) for i in range(len(snap)) if snap[i] != s2[i]][:1])
    ok(r['ok'] and r['dry'] and r['applied'] == 2 and s2 == snap and R("UNDO.length") == u2, 'Check only lists changes and changes nothing')
    # devices and clips
    dv = R("(()=>{for(const t of S.tracks)for(const f of t.fx||[]){const D=FXDEF[f.type];if(!D)continue;for(const[k,d] of Object.entries(D.p))if(Array.isArray(d)&&typeof d[0]==='number'&&typeof f.p[k]==='number')return{t:t.id,i:S.tracks.indexOf(t),f:f.id,k,min:d[0],max:d[1]}}return null})()")
    if dv:
        c = "const t=al.project.tracks[%d]; const d=t.devices.find(x=>x.id==%s); d.set(%s, %s); d.set(%s, %s)" % (dv['i'], json.dumps(dv['f']), json.dumps(dv['k']), dv['max'], json.dumps(dv['k']), dv['max'] + 1000)
        r = A("return await xtSrRun(%s,{})" % json.dumps(c))
        ok(r['applied'] == 1 and len(r['refused']) == 1 and 'range' in r['refused'][0]['why'], 'device parameter inside its range applied, outside refused', str(r['refused']))
        ok(R("trkById(%s).fx.find(f=>f.id==%s).p[%s]" % (json.dumps(dv['t']), json.dumps(dv['f']), json.dumps(dv['k']))) == dv['max'], 'device value set')
        R("undo()")
    else:
        ok(True, 'no device with a number parameter in the demo (skipped)')
    cl = R("(()=>{for(const t of S.tracks)for(const c of t.clips)if(Array.isArray(c.notes)&&c.notes.length>2)return{i:S.tracks.indexOf(t),c:c.id,n:c.notes.length,l:c.notes[0].l}})()")
    code = "const c=al.project.tracks[%d].clips.find(c=>c.id==%s); c.setNote(0,{length:c.notes[0].length/2}); c.removeNote(1); c.removeNote(1); c.addNote({start:0,length:1,pitch:60,velocity:0.5}); c.setNote(2,{pitch:200}); c.set({name:'Edited'})" % (cl['i'], json.dumps(cl['c']))
    r = A("return await xtSrRun(%s,{})" % json.dumps(code))
    ok(r['applied'] == 4 and len(r['refused']) == 2, 'clip and note changes: 4 applied, double removal and pitch 200 refused', str(r['refused']))
    after = R("(()=>{const c=S.tracks[%d].clips.find(c=>c.id==%s);return{n:c.notes.length,l:c.notes[0].l,name:c.name}})()" % (cl['i'], json.dumps(cl['c'])))
    ok(after['n'] == cl['n'] - 1 + 1 - 0 and after['name'] == 'Edited' and abs(after['l'] - cl['l'] / 2) < 1e-6, 'notes edited by their original numbers', str((after, cl)))
    R("undo()")
    # errors, limits, sandbox
    r = A("return await xtSrRun('throw new Error(\"boom\")',{})")
    ok(not r['ok'] and 'boom' in r['error'], 'a thrown error is reported')
    r = A("return await xtSrRun('const a = ;',{})")
    ok(not r['ok'], 'a syntax error is reported', str(r['error']))
    r = A("return await xtSrRun('while(true){}',{limit:300,noAsk:true})")
    ok(not r['ok'] and r['stopped'] == 'time', 'an endless loop is stopped at the limit', str(r['stopped']))
    r = A("return await xtSrRun('try{await fetch(\"https://example.org/\");console.log(\"NET\")}catch(e){console.log(\"blocked\")}; console.log(typeof document, typeof window, typeof localStorage, typeof UI)',{})")
    ok(any(l['v'] == 'blocked' for l in r['logs']) and not any(l['v'] == 'NET' for l in r['logs']) and any(l['v'] == 'undefined undefined undefined undefined' for l in r['logs']), 'no network, no page', str(r['logs']))
    r = A("return await xtSrRun('al.project.tracks[0].volume = 12; al.project.tracks.push(1)',{})")
    ok(R("S.tracks[0].vol") != 10 ** (12 / 20), 'the copy is frozen: writing to it does nothing to the project')
    r = A("return await xtSrRun('// @runs at start\\nconsole.log(1)',{})")
    ok(not r['ok'] and 'later step' in r['error'], 'a script that wants to stay is not run')
    # the tab
    R("xtSrOpen()"); pg.wait_for_timeout(300)
    ok(R("!!document.querySelector('#xtWs .xtsr') && document.querySelector('#xtWs .xtwb').classList.contains('xtscron')"), 'Scripts tab opens')
    R("UI.xtScr=[]; xtSrNew('Ex', XTSR.EX[2][1]); XTSR.sel=xtSrList()[0].id; xtSrDraw(true)")
    pg.click('#xtWs [data-xr="run"]'); pg.wait_for_timeout(1500)
    txt = R("document.querySelector('#xtWs .xtsrrep').textContent")
    ok('Applied 0 of 0' in txt and 'Tempo' in txt, 'tab shows the result and the console lines', txt[:120])
    R("xtChgTab('chg')")
    ok(R("!document.querySelector('#xtWs .xtwb').classList.contains('xtscron')"), 'leaving the tab hides it')
    errs = [e for e in errs if 'sandboxed' not in e]
    ok(not errs, 'no page errors', str(errs[:2]))
    b.close()
print('%d of %d' % (N[1], N[0]))
if FAIL: print('FAILED:', FAIL); sys.exit(1)
