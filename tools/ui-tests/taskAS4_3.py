#!/usr/bin/env python3
# for: task AS4
"""Task AS4 C3: Proxima Centauri's cockpit (lane AS2's drop-in) in front of the plain panel. The cockpit is the default view and
   mounts once per panel build; every id of the contract is a control of the cockpit; moving a control by the keyboard, a mode
   button and the text box reach the song and the engine message; a stand-in report (the meter line's "di") moves it, it rests when
   the reports stop and draws nothing while idle or hidden; the switch Cockpit / Plain swaps the views and is remembered; the cost
   of a frame with a changing report; screenshots at 2194x1139 at 1.75x, dark and Light; no console errors.
   python3 tools/ui-tests/taskAS4_3.py [index.html] [out dir]"""
import sys, os, json, math
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const AS4API={live(){},cmd(){return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},on(f){return()=>{}},project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=AS4API;NBE.on=true;NBE.ready=true;"""
def rep(k, voices=1):
    w = [round(math.sin(2 * math.pi * i / 48 + k * .3) * (.6 + .3 * math.sin(k * .1)), 4) for i in range(48)]
    return [1, voices, .3 + .2 * math.sin(k * .07), 0, 500 + 200 * math.sin(k * .05), 1500, .8, .5, .3, 3, 5 if k % 2 else 3, .7, -1, -1] + w
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("delete UI.as4View;runCommand('inst.acen.add');renderFx()"); pg.wait_for_timeout(500)
    st = J("AS4_HOOKS.stat()")
    ok(J("!!fxin.querySelector('.as4cd .as4ck canvas')") and st['ck'] is not None, 'the cockpit is the default view and is mounted', st)
    m0 = st['mounts']; R("changed(false);changed(false)")
    ok(J("AS4_HOOKS.stat().mounts") == m0, 'a change that does not rebuild the panel keeps the same cockpit')
    ids = [k for k in J("Object.keys(AS4.p).concat(Object.keys(AS4.sw),Object.keys(AS4.init))") if k not in ('sname', 'abd', 'text', 'mode', 'w1note', 'w2note', 'penv', 'ptime', 'accent', 'tloop')]  # the Wave notes: plain panel only (taskAS4_4), AS2 needs; API 34: AS3 R4e's four knobs are on the plain panel only, AS2 needs
    have = J("(()=>{const i=AS4_HOOKS.ck().ids;return Object.keys(i.numbers).concat(Object.keys(i.choices),Object.keys(i.aims))})()")
    miss = [k for k in ids if k not in have]
    ok(not miss, 'every id of the contract is a control of the cockpit (%d ids)' % len(ids), miss)
    R(STUB + "true")
    # keyboard on a crystal (the cockpit's hidden slider), a mode button, the text box
    c0 = J("S.tracks[1].inst.charge")
    pg.locator('#fxin .as4ck input[data-id="charge"]').first.focus(); pg.keyboard.press('ArrowUp'); pg.keyboard.press('ArrowUp'); pg.wait_for_timeout(100)
    c1 = J("S.tracks[1].inst.charge")
    ok(c1 > c0, 'the arrow keys on the Charge crystal raise Charge in the song', (c0, c1))
    R("fxin.querySelector('.as4ck button[data-m=\"0\"]').click()")
    ok(J("S.tracks[1].inst.mode") == 'Hover', 'the mode button Hover sets the mode', J("S.tracks[1].inst.mode"))
    pg.locator('#fxin .as4ck input[type="text"]').first.click(); pg.keyboard.type('we come in peace'); pg.wait_for_timeout(100)
    ok(J("S.tracks[1].inst.text") == 'we come in peace' and J("S.playing||false") is False, 'typing in the cockpit\'s text box writes the text (Space does not start the transport)', J("S.tracks[1].inst.text"))
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    ok(M.get('charge') == c1 and M.get('mode') == 'Hover' and M.get('text') == 'we come in peace', 'the cockpit\'s changes reach the engine message', {k: M.get(k) for k in ('charge', 'mode', 'text')})
    R("AS4_HOOKS.ck().changed('lsync')"); ok(J("S.tracks[1].inst.lsync") in ('Free', 'Note'), 'the song keeps its own words for the choices')
    # undo: one step for the two arrow presses (800 ms)
    R("undo()"); ok(J("S.tracks[1].inst.mode") != 'Hover' or J("S.tracks[1].inst.charge") != c1, 'undo takes the last cockpit change back')
    R("renderFx()"); pg.wait_for_timeout(200)
    # the report moves it, it rests when idle
    tid = J("String(S.tracks[1].id)")
    R("AS4_HOOKS.reset()")
    for i in range(30): R("AS4_HOOKS.feed(%s,%s);AS4_HOOKS.tick()" % (json.dumps(tid), json.dumps(rep(i))))
    s1 = J("AS4_HOOKS.stat()")
    ok(s1['draws'] >= 25 and s1['ck']['draws'] > 0, 'a stand-in report moves the cockpit', s1)
    R("AS4_HOOKS.feed(%s,%s);AS4_HOOKS.tick()" % (json.dumps(tid), json.dumps(rep(0, 0)[:1] + [0] + rep(0, 0)[2:5] + [0, 0, 0] + rep(0, 0)[9:])))
    pg.wait_for_timeout(1200); R("AS4_HOOKS.tick();AS4_HOOKS.tick()")
    busy = J("as4cBusy(performance.now())"); d0 = J("AS4_HOOKS.stat().draws")
    for i in range(60): R("AS4_HOOKS.tick()")
    ok(not busy and J("AS4_HOOKS.stat().draws") == d0, 'when the reports stop it rests: no frames asked for and nothing drawn in 60 ticks', (busy, d0))
    # hidden: the feed goes on, nothing is drawn
    R("fxin.querySelector('.as4ck').style.display='none'"); pg.wait_for_timeout(300); d1 = J("AS4_HOOKS.stat().draws")
    for i in range(20): R("AS4_HOOKS.feed(%s,%s);AS4_HOOKS.tick()" % (json.dumps(tid), json.dumps(rep(i))))
    ok(J("AS4_HOOKS.stat().draws") == d1 and not J("as4cBusy(performance.now())"), 'hidden, it draws nothing and asks for no frames', J("AS4_HOOKS.stat()"))
    R("fxin.querySelector('.as4ck').style.display=''"); pg.wait_for_timeout(300)
    # the cost of a frame with a changing report (the wide view, 1600 x 1000 here)
    R("AS4_HOOKS.reset()")
    for i in range(240): R("AS4_HOOKS.feed(%s,%s);AS4_HOOKS.tick()" % (json.dumps(tid), json.dumps(rep(i))))
    s2 = J("AS4_HOOKS.stat()")
    print('  cost: %.3f ms a frame (mean of %d), worst %.2f ms, level %s' % (s2['ms'], s2['draws'], s2['max'], s2['ck']['lod']))
    ok(s2['draws'] >= 200, 'it draws on every frame with a new report', s2['draws'])
    # the switch
    R("fxin.querySelector('[data-as4v=\"plain\"]').click()"); pg.wait_for_timeout(200)
    ok(J("UI.as4View") == 'plain' and J("!!fxin.querySelector('.as4d .as4body')") and J("AS4_HOOKS.ck()===null"), 'Plain shows the plain panel and removes the cockpit')
    ok(J("!!fxin.querySelector('.as4d [data-as4v=\"cockpit\"]')"), 'the plain panel has the switch back to the cockpit')
    R("fxin.querySelector('[data-as4v=\"cockpit\"]').click()"); pg.wait_for_timeout(200)
    ok(J("UI.as4View") == 'cockpit' and J("!!AS4_HOOKS.ck()"), 'Cockpit brings the cockpit back')
    R("NBE.on=false;renderFx()"); pg.wait_for_timeout(100)
    ok('421Thalamus only' in J("fxin.querySelector('.as4cv').textContent"), 'with the web engine the strip says it plays in 421Thalamus only')
    shots = []
    for mode in ('dark', 'light'):
        c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
        p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
        p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
        p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
        p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
        R2 = lambda c: p2.evaluate("c=>AudioLab.run(c)", c)
        if mode == 'light': R2("(()=>{const l=(window.TM_HOOKS&&TM_HOOKS.list?TM_HOOKS.list():[]).find(x=>x.modes&&x.modes.includes('light'));if(l)tmApply(l.id)})()")
        R2(STUB + "runCommand('inst.acen.add');const I=S.tracks[1].inst;I.belly=0;I.e1x=-50;I.e1y=30;I.e3x=60;I.e3y=-20;I.text='we come in peace';I.focus=70;I.a2=-6;I.a3=-9;I.w1to='charge';renderFx()"); p2.wait_for_timeout(800)
        t2 = p2.evaluate("()=>AudioLab.run('String(S.tracks[1].id)')")
        for i in range(8): R2("AS4_HOOKS.feed(%s,%s);AS4_HOOKS.tick()" % (json.dumps(t2), json.dumps(rep(i))))
        p2.wait_for_timeout(300)
        el = p2.query_selector('#fxin .as4d'); path = os.path.join(OUT, 'as4_c3_%s.png' % mode)
        (el or p2).screenshot(path=path); shots.append(path); p2.screenshot(path=os.path.join(OUT, 'as4_c3_%s_full.png' % mode)); c2.close()
    ok(all(os.path.exists(x) for x in shots), 'screenshots at 2194x1139 at 1.75x, dark and Light', shots)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
