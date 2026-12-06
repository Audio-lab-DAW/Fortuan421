#!/usr/bin/env python3
# for: task AS4
"""Task AS4 C5: AS1's presets play 6 dB louder (the Level raised for 421Thalamus's headroom, lane AS3 R4b); the cockpit follows a knob
   moved by automation (paEnum's set): the id is taken in at the next cockpit frame, nothing is kept while the plain panel shows;
   screenshot of the cockpit at 2194x1139 at 1.75x; no console errors.
   python3 tools/ui-tests/taskAS4_5.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const AS4API={live(){},cmd(c,o){return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},on(f){return()=>{}},project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=AS4API;NBE.on=true;NBE.ready=true;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB + "runCommand('inst.acen.add');UI.as4View='cockpit';renderFx()"); pg.wait_for_timeout(600)
    ok(J("AS4J.lift") == 6 and J("AS4.PRE.needle.set.level") == 1.5 and J("AS4.PRE.geigerfield.set.level") == 4.5 and J("as4Params('init').level") == -6,
       'AS1\'s preset Levels are 6 dB up (Needle -4.5 to 1.5 dB), Default stays at -6 dB', J("[AS4.PRE.needle.set.level,AS4.PRE.geigerfield.set.level]"))
    ok(J("!!AS4_HOOKS.ck()"), 'the cockpit is mounted')
    # spy on the cockpit's changed()
    R("window.AS4CH=[];const c=AS4_HOOKS.ck(),f=c.changed;c.changed=function(id){AS4CH.push(id===undefined?'*':id);return f.apply(this,arguments)}")
    R("const id='c:'+S.tracks[1].id+':acen:charge';PAREG.clear();for(const e of paEnum())PAREG.set(e.id,e);const e=PAREG.get(id);e.set(e.spec.v(.9))")
    ok(J("AS4_HOOKS.dirty()") == ['charge'], 'an automation write marks the id for the cockpit', J("AS4_HOOKS.dirty()"))
    R("AS4_HOOKS.tick()")
    ok(J("AS4CH").count('charge') == 1 and J("AS4_HOOKS.dirty()") == [] and abs(J("AS4CK.V.charge") - J("S.tracks[1].inst.charge")) < 1e-9,
       'the next cockpit frame takes it in (ck.changed(\'charge\')) with the song\'s value', (J("AS4CH"), J("AS4CK.V.charge"), J("S.tracks[1].inst.charge")))
    R("const e=PAREG.get('c:'+S.tracks[1].id+':acen:abd');e.set(1);AS4_HOOKS.tick()")
    ok('abd' in J("AS4CH") and J("AS4CK.V.abd") == 1, 'Abduct automated shows the pull in the cockpit')
    R("UI.as4View='plain';renderFx()"); pg.wait_for_timeout(200)
    R("PAREG.clear();for(const e of paEnum())PAREG.set(e.id,e);const e=PAREG.get('c:'+S.tracks[1].id+':acen:focus');e.set(e.spec.v(.2))")
    ok(J("AS4_HOOKS.dirty()") == [] and not J("!!AS4_HOOKS.ck()"), 'with the plain panel nothing is kept for the cockpit')
    R("UI.as4View='cockpit';renderFx()"); pg.wait_for_timeout(300)
    ok(J("AS4_HOOKS.stat().vis") is True, 'the cockpit comes back')
    c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
    p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
    p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
    p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    p2.evaluate("c=>AudioLab.run(c)", STUB + "runCommand('inst.acen.add');UI.as4View='cockpit';instApply(S.tracks[1].inst,'needle');renderFx()"); p2.wait_for_timeout(1500)
    shot = os.path.join(OUT, 'taskAS4_5_cockpit.png'); p2.screenshot(path=shot); c2.close()
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
