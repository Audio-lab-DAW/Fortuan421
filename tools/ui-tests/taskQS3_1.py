#!/usr/bin/env python3
# for: task QS3
"""Task QS3 Q1: Quasar ('quasar'), the page side of the black hole instrument. With a stand-in 421Thalamus: the instrument is in the
   browser right after the Kick designer with its own logo; a new Quasar track has every id of docs/quasar-instrument.md section 4
   and the Black Hole's ids (docs/black-hole-device.md section 4, minus trig, gnote, gsync, listen) with the contract's range and
   default; every id reaches the engine message (nbScene); a knob and a switch change reach it; automation lanes exist for every knob
   and reach the engine's lane list; Set B, A/B and the add command work; the song saved as .421 and reopened keeps every value
   and State B; the panel shows Fate first and the 421Thalamus-only note when the web engine plays, which stays silent; no errors.
   Screenshots of the panel at 2194x1139 at 1.75x, dark and Light, go to the out dir.
   python3 tools/ui-tests/taskQS3_1.py [index.html] [out dir]"""
import sys, os, json, re
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
HERE = os.path.dirname(os.path.abspath(__file__))
def table(path, head, stop):
    d = open(os.path.join(HERE, '..', '..', 'docs', path), encoding='utf-8').read().split(head)[1].split(stop)[0]
    nums, sws = {}, {}
    for ln in d.splitlines():
        c = [x.strip() for x in ln.strip().strip('|').split('|')]
        if len(c) != 5 or not c[1] or c[1] == 'id' or c[1].startswith('-'): continue
        ids = [x.strip() for x in c[1].split(',')]; defs = [x.strip() for x in c[4].split(',')]
        rng = re.findall(r'(-?[\d.]+)\.\.(-?[\d.]+)', c[3].replace(' 000', '000')); ri = 0
        for i, k in enumerate(ids):
            dv = defs[i] if i < len(defs) else defs[-1]
            if re.fullmatch(r'-?[\d.]+', dv) and rng:
                r = rng[min(ri, len(rng) - 1)]; ri += 1; nums[k] = (float(r[0]), float(r[1]), float(dv))
            else: sws[k] = dv
    return nums, sws
QN, QW = table('quasar-instrument.md', '## 4. Parameters', '**Real scale**')
HN, HW = table('black-hole-device.md', '## 4. Parameters', '\n---\n')
for k in ('trig', 'gnote', 'gsync', 'listen'): HW.pop(k, None)
for k in ('blue', 'hout', 'shold', 'smute'): HN.pop(k, None); HW[k] = '0'
QW.pop('b', None); HW.pop('b', None)
STUB = """window.QSC=[];const QSAPI={live(){},cmd(c,o){QSC.push([c,o]);return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){QSC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=QSAPI;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    ok(len(QN) >= 40 and len(HN) >= 45 and 'fate' in QW and 'mtab' in QW, 'the two contract tables were read', (len(QN), len(QW), len(HN), len(HW)))
    ok(R("!!PRESETS.quasar&&PRESETS.quasar.name==='Quasar'&&!!LOGO.quasar&&!!IPRE.quasar&&!!PZDEV.quasar"), 'Quasar is an instrument with its own logo, presets and panel')
    g = J("(IBG.find(x=>x[2].includes('quasar'))||[0,0,[]])[2]")
    ok('kick' in g and g.index('quasar') == g.index('kick') + 1, 'in the browser right after the Kick designer', g)
    ok('421Thalamus only' in J("PRESETS.quasar.desc"), 'the description says it plays in 421Thalamus only')
    R("runCommand('inst.quasar.add')")
    ok(J("S.tracks.length") == 2 and J("S.tracks[1].inst.preset") == 'quasar' and J("selT===S.tracks[1].id"), 'inst.quasar.add makes a selected Quasar track')
    I = J("S.tracks[1].inst"); P = J("qsAllP()")
    bad = []
    for k, (lo, hi, d) in list(QN.items()) + list(HN.items()):
        if k not in P or abs(P[k][0] - lo) > 1e-9 or abs(P[k][1] - hi) > 1e-9 or abs(P[k][2] - d) > 1e-9 or abs(I.get(k, 1e9) - d) > 1e-9: bad.append((k, P.get(k), (lo, hi, d), I.get(k)))
    for k, d in list(QW.items()) + list(HW.items()):
        v = I.get(k)
        if k == 'mtab': good = v == 'basic'
        elif d in ('0', '1'): good = v == int(d)
        else: good = str(v) == d
        if not good: bad.append((k, v, d))
    ok(not bad and I.get('b') == {}, 'every id of both contracts, with its range and default (%d knobs, %d switches)' % (len(QN) + len(HN), len(QW) + len(HW)), bad[:6])
    # the engine message
    R(STUB + "NBE.on=true;NBE.ready=true")
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    miss = [k for k in list(QN) + list(QW) + list(HN) + list(HW) if k not in (M or {})]
    ok(M and M.get('preset') == 'quasar' and not miss, 'every id reaches the engine message (nbScene)', miss[:6])
    R("renderFx();CT.get('fx:qs:bin').set(-12);S.tracks[1].inst.fate='Orbit';changed(false)")
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    ok(M['bin'] == -12 and M['fate'] == 'Orbit', 'a knob and a switch change reach the scene', (M['bin'], M['fate']))
    # automation
    E = J("paEnum().filter(e=>e.id.startsWith('c:'+S.tracks[1].id+':qs:')).map(e=>e.id.split(':').pop())")
    ok(set(P) <= set(E), 'every knob has an automation lane id c:<track>:qs:<id>', sorted(set(P) - set(E))[:6])
    R("S.pauto=S.pauto||{};S.pauto['c:'+S.tracks[1].id+':qs:rspin']=[{b:0,v:.2},{b:4,v:.9}];PAREG.clear();for(const e of paEnum())PAREG.set(e.id,e)")
    L = J("nbAutoList().filter(o=>o.k==='inst'&&o.key==='rspin')")
    ok(len(L) == 1 and L[0]['n'] == J("String(S.tracks[1].id)"), 'an automated knob reaches the engine lane list (key rspin)', L[:1])
    R("delete S.pauto['c:'+S.tracks[1].id+':qs:rspin']")
    # Set B, A/B
    ok(J("!!xtCommands().get('inst.quasar.setB')&&!!xtCommands().get('inst.quasar.ab')&&!!xtCommands().get('inst.quasar.add')"), 'the commands are registered (inst.quasar.add, setB, ab)')
    R("S.tracks[1].inst.shift=19;runCommand('inst.quasar.setB')")
    B = J("S.tracks[1].inst.b")
    ok(B.get('shift') == 19 and B.get('bin') == -12 and B.get('fate') == 'Orbit' and 'morph' not in B and 'b' not in B, 'Set B stores every knob and switch (not Morph, not B)')
    R("runCommand('inst.quasar.ab')"); m1 = J("S.tracks[1].inst.morph"); R("runCommand('inst.quasar.ab')"); m2 = J("S.tracks[1].inst.morph")
    ok(m1 == 100 and m2 == 0, 'A/B jumps Morph to 100 % and back to 0', (m1, m2))
    # saved as .421 and reopened
    R("const I=S.tracks[1].inst;I.event='Jet';I.bsync='Dotted';I.bnote='1/4';I.mtab='glass';I.real=1;I.msun=36e6;I.blue=1;I.morph=37;changed(false)")
    want = J("S.tracks[1].inst")
    r = R("""(async()=>{const p={id:'qs3test',name:'qs3',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'qs3.421'));const t=K.project.tracks.find(x=>x.inst&&x.inst.preset==='quasar');return t?t.inst:null})()""")
    diff = [k for k in want if json.dumps(want[k], sort_keys=True) != json.dumps((r or {}).get(k), sort_keys=True)]
    ok(r and not diff, 'saved as .421 and reopened: every value and State B come back', diff[:6])
    # the panel
    R("NBE.on=false;renderFx()")
    H = J("(()=>{const d=fxin.querySelector('.qsd');if(!d)return null;return{fate:[...d.querySelectorAll('[data-qsb^=\"fate:\"]')].map(b=>b.textContent),kn:d.querySelectorAll('[data-c^=\"fx:qs:\"]').length,note:d.textContent.includes('Quasar plays in 421Thalamus only')||(!!d.querySelector('canvas.qsviz')&&!qsNative()&&String(qsvStill).includes('Quasar plays in 421Thalamus only')),raised:d.textContent.includes('raised ')}})()")
    ok(H and H['fate'] == ['Collapse', 'Orbit', 'Merge', 'Flyby', 'Drone', 'Event'], 'the panel starts with Fate: what a note does', H and H['fate'])
    ok(H and H['kn'] >= 40 and H['note'] and H['raised'], 'the generators knobs, the note for the web engine and the Real scale read-out', H)
    R("fxin.querySelector('[data-qsb=\"fate:Flyby\"]').click()")
    ok(J("S.tracks[1].inst.fate") == 'Flyby', 'a click on Flyby sets the Fate')
    n0 = J("fxin.querySelectorAll('[data-c^=\"fx:qs:\"]').length")
    R("fxin.querySelector('[data-qsb=\"fold:hole\"]').click()")
    n1 = J("fxin.querySelectorAll('[data-c^=\"fx:qs:\"]').length")
    ok(n1 >= n0 + 20, 'opening the hole shows its sections (the Black Hole knobs; the effect folds five of them the first time)', (n0, n1))
    # the web engine plays nothing for Quasar (and says so once)
    u = J("(()=>{ensureCtx();const r=synth0(ctx,S.tracks[1].inst,ctx.destination,60,ctx.currentTime,.2,.8);const h=voiceOn(S.tracks[1],60,.8);if(h&&h.off)h.off();return[r===undefined,!!(h&&h.off),qsWarned]})()")
    ok(u == [True, True, True], 'the web engine stays silent for Quasar and shows the 421Thalamus note once', u)
    # screenshots at the user's size
    shots = []
    for mode in ('dark', 'light'):
        c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
        p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
        p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
        p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
        p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
        R2 = lambda c: p2.evaluate("c=>AudioLab.run(c)", c)
        if mode == 'light': R2("(()=>{const l=(window.TM_HOOKS&&TM_HOOKS.list?TM_HOOKS.list():[]).find(x=>x.modes&&x.modes.includes('light'));if(l)tmApply(l.id)})()")
        R2("runCommand('inst.quasar.add');S.tracks[1].inst.dspots=3;renderFx()"); p2.wait_for_timeout(1200)
        path = os.path.join(OUT, 'qs3_q1_%s.png' % mode); el = p2.query_selector('#fxin .qsd')
        (el or p2).screenshot(path=path); shots.append(path); c2.close()
    ok(all(os.path.exists(x) for x in shots), 'screenshots at 2194x1139 at 1.75x, dark and Light', shots)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
