#!/usr/bin/env python3
# for: task AS4
"""Task AS4 C1: Proxima Centauri ('acen'), the page side of the alien spaceship synth. With a stand-in 421Thalamus: the instrument is
   in the browser after Acid with its own logo; a new track has every id of docs/alpha-centauri-instrument.md section 2 with the
   contract's range and default; every id reaches the engine message (nbScene), the text and the sample's reference too; a knob, a
   choice, the text and Abduct reach it; automation lanes exist for every knob; Set B, A/B and the commands work; the song saved as
   .421 and reopened keeps every value, the text, State B and the dropped sample; the panel shows the 421Thalamus-only note and the
   web engine stays silent; no console errors. Screenshots of the panel at 2194x1139 at 1.75x, dark and Light, go to the out dir.
   python3 tools/ui-tests/taskAS4_1.py [index.html] [out dir]"""
import sys, os, json, re
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
HERE = os.path.dirname(os.path.abspath(__file__))
doc = open(os.path.join(HERE, '..', '..', 'docs', 'alpha-centauri-instrument.md'), encoding='utf-8').read().split('## 2. Parameters')[1].split('Changed by AS1 run 1')[0]
IDS, NUM, RNG = [], {}, {}
for ln in doc.splitlines():
    c = [x.strip() for x in ln.strip().strip('|').split('|')]
    if len(c) != 5 or c[1] in ('', 'id') or c[1].startswith('-'): continue
    ids = [x.strip() for x in re.sub(r'\(.*?\)', '', c[1]).split(',')]
    if c[1].startswith('env '): ids = ['aa', 'ah', 'ad', 'as', 'ar', 'ma', 'mh', 'md', 'ms', 'mr', 'mto', 'mamt']
    if c[1].startswith('w1rate'): ids += ['w2rate', 'w2sync', 'w2shape', 'w2to', 'w2amt']
    ids = [x for x in ids if re.fullmatch(r'[a-z0-9]+', x)]; IDS += ids
    defs = [x.strip() for x in c[4].split(',')]; rngs = [x.strip() for x in c[3].split(',')]
    for i, k in enumerate(ids[:len(defs)]):
        if re.fullmatch(r'-?[\d.]+', defs[i]): NUM[k] = float(defs[i])
    if len(rngs) == len(ids):
        for i, k in enumerate(ids):
            m = re.match(r'(-?[\d.]+)\.\.(-?[\d.]+)', rngs[i])
            if m: RNG[k] = (float(m.group(1)), float(m.group(2)))
for k in ('e1x', 'e1y', 'e2x', 'e2y', 'e3x', 'e3y'): RNG[k] = (-100, 100)
WORDS = {'mode': 'Pulse', 'iso': 'basic', 'lsync': 'Free', 'lnote': '1/16', 'config': 'Delta', 'bpol': 'All', 'fshape': 'Detune', 'text': '', 'tstep': '1/8', 'tsync': 'Note',
         'abdir': 'Up', 'absync': 'Note', 'abnote': '1/1', 'enote': '1/8 dotted', 'w1sync': 'Free', 'w1shape': 'Sine', 'w1to': '', 'w2sync': 'Free', 'w2shape': 'Sine', 'w2to': '', 'mto': ''}
STUB = """window.AS4C=[];const ASAPI={live(){},cmd(c,o){AS4C.push([c,o]);return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){AS4C.push(['project',scene,bufs]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=ASAPI;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    ok(len(IDS) >= 100 and len(NUM) >= 60, 'the contract table was read', (len(IDS), len(NUM), len(RNG)))
    ok(R("!!PRESETS.acen&&PRESETS.acen.name===ACEN_NAME&&ACEN_NAME==='Proxima Centauri'&&!!LOGO.acen&&!!IPRE.acen&&!!PZDEV.acen"), 'Proxima Centauri is an instrument with its own logo, presets and panel; the name lives in ACEN_NAME')
    g = J("(IBG.find(x=>x[2].includes('acen'))||[0,0,[]])[2]")
    ok('acid' in g and g.index('acen') == g.index('acid') + 1, 'in the browser right after Acid', g)
    ok('421Thalamus only' in J("PRESETS.acen.desc"), 'the description says it plays in 421Thalamus only')
    R("runCommand('inst.acen.add')")
    ok(J("S.tracks.length") == 2 and J("S.tracks[1].inst.preset") == 'acen' and J("selT===S.tracks[1].id"), 'inst.acen.add makes a selected Proxima Centauri track')
    I = J("S.tracks[1].inst"); P = J("AS4.p")
    bad = []
    for k in IDS:
        if k == 'b': ok(I.get('b') == {}, 'State B starts empty'); continue
        if k in WORDS:
            if I.get(k) != WORDS[k]: bad.append((k, I.get(k), WORDS[k]))
            continue
        if k not in I: bad.append((k, 'missing')); continue
        if k in NUM and abs(I[k] - NUM[k]) > 1e-9: bad.append((k, I[k], NUM[k]))
        if k in RNG and (k not in P or abs(P[k][0] - RNG[k][0]) > 1e-9 or abs(P[k][1] - RNG[k][1]) > 1e-9): bad.append((k, P.get(k), RNG[k]))
    ok(not bad, 'every id of the contract (%d) with its range and default' % len(IDS), bad[:8])
    ok(I['aa'] == .002 and I['ad'] == .4 and I['as'] == 30 and I['ar'] == .15, "the amp envelope has AS3's defaults (a fast pluck)")
    # the engine message
    R(STUB + "NBE.on=true;NBE.ready=true")
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    miss = [k for k in IDS if k not in (M or {})]
    ok(M and M.get('preset') == 'acen' and not miss, 'every id reaches the engine message (nbScene)', miss[:8])
    R("UI.as4View='plain';renderFx();CT.get('fx:acen:charge').set(4);const I=S.tracks[1].inst;I.mode='Hover';I.text='take me to your leader';I.w1to='charge,a1amt';as4Abduct(S.tracks[1],1)")
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    ok(M['charge'] == 4 and M['mode'] == 'Hover' and M['text'] == 'take me to your leader' and M['w1to'] == 'charge,a1amt' and M['abd'] == 1, 'a knob, a mode, the text, the aims and Abduct reach the scene',
       {k: M.get(k) for k in ('charge', 'mode', 'text', 'w1to', 'abd')})
    R("as4Abduct(S.tracks[1],0)")
    # a sample as the isotope: its reference goes along as sfile with the buffer
    R("(()=>{ensureCtx();const B=ctx.createBuffer(1,4800,48000);const d=B.getChannelData(0);for(let i=0;i<d.length;i++)d[i]=Math.sin(i/7)*.5;const id=addBuf(B);const I=S.tracks[1].inst;I.buf=id;I.sname='zap.wav';I.iso='sample';changed(false)})()")
    sf = J("(()=>{const I=niSmpInst(S.tracks[1].inst,[]);return{sfile:I.sfile||null,iso:I.iso}})()")
    ok(sf['sfile'] and sf['iso'] == 'sample', 'the dropped sample reaches the engine as sfile (niSmpInst)', sf)
    # automation
    E = J("paEnum().filter(e=>e.id.startsWith('c:'+S.tracks[1].id+':acen:')).map(e=>e.id.split(':').pop())")
    ok(set(P) <= set(E) and 'abd' in E, 'every knob and Abduct have an automation lane id c:<track>:acen:<id>', sorted(set(P) - set(E))[:6])
    R("S.pauto=S.pauto||{};S.pauto['c:'+S.tracks[1].id+':acen:half']=[{b:0,v:20},{b:4,v:90}];PAREG.clear();for(const e of paEnum())PAREG.set(e.id,e)")
    L = J("nbAutoList().filter(o=>o.k==='inst'&&o.key==='half')")
    ok(len(L) == 1 and L[0]['n'] == J("String(S.tracks[1].id)"), 'an automated knob reaches the engine lane list (key half)', L[:1])
    R("delete S.pauto['c:'+S.tracks[1].id+':acen:half']")
    # Set B, A/B, commands
    ok(J("['inst.acen.add','inst.acen.setB','inst.acen.ab','inst.acen.abduct','inst.acen.loadSample'].every(c=>!!xtCommands().get(c))"), 'the commands are registered')
    R("S.tracks[1].inst.fus=33;runCommand('inst.acen.setB')")
    B = J("S.tracks[1].inst.b")
    ok(B.get('fus') == 33 and B.get('mode') == 'Hover' and B.get('text') == 'take me to your leader' and 'morph' not in B and 'b' not in B and 'abd' not in B, 'Set B stores every knob, switch and the text (not Morph, B or Abduct)')
    R("runCommand('inst.acen.ab')"); m1 = J("S.tracks[1].inst.morph"); R("runCommand('inst.acen.ab')"); m2 = J("S.tracks[1].inst.morph")
    ok(m1 == 100 and m2 == 0, 'A/B jumps Morph to 100 % and back to 0', (m1, m2))
    R("runCommand('inst.acen.abduct')"); a1 = J("S.tracks[1].inst.abd"); R("runCommand('inst.acen.abduct')"); a2 = J("S.tracks[1].inst.abd")
    ok(a1 == 1 and a2 == 0, 'the Abduct command pulls and lets go', (a1, a2))
    # saved as .421 and reopened
    R("const I=S.tracks[1].inst;I.lnote='1/8 triplet';I.config='Omicron';I.w2shape='Flight';I.mto='half';I.morph=37;I.e2x=-40;changed(false)")
    want = J("S.tracks[1].inst")
    r = R("""(async()=>{const p={id:'as4test',name:'as4',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'as4.421'));const t=K.project.tracks.find(x=>x.inst&&x.inst.preset==='acen');
      const E=t&&BUFS.get(t.inst.buf);return t?{inst:t.inst,len:E&&E.buf?E.buf.length:0}:null})()""")
    diff = [k for k in want if json.dumps(want[k], sort_keys=True) != json.dumps(((r or {}).get('inst') or {}).get(k), sort_keys=True)]
    ok(r and not diff, 'saved as .421 and reopened: every value, the text and State B come back', diff[:6])
    ok(r and r['len'] == 4800, 'the dropped sample comes back with the song', r and r.get('len'))
    # the panel
    R("NBE.on=false;UI.as4View='plain';renderFx()")
    H = J("(()=>{const d=fxin.querySelector('.as4d');if(!d)return null;return{modes:[...d.querySelectorAll('[data-as4b^=\"mode:\"]')].map(b=>b.textContent),kn:d.querySelectorAll('[data-c^=\"fx:acen:\"]').length,note:d.textContent.includes('Proxima Centauri plays in 421Thalamus only'),txt:!!d.querySelector('input[data-as4t]')}})()")
    ok(H and H['modes'] == ['Hover', 'Pulse', 'Tick', 'Beam', 'Warp', 'Talk'], 'the panel starts with the six modes', H and H['modes'])
    ok(H and H['kn'] >= 30 and H['note'], 'knobs and the note for the web engine', H)
    R("fxin.querySelector('[data-as4b=\"mode:Tick\"]').click()")
    ok(J("S.tracks[1].inst.mode") == 'Tick', 'a click on Tick sets the mode')
    R("fxin.querySelector('[data-as4b=\"fold:tx\"]').click()")
    inp = pg.locator('#fxin .as4d input[data-as4t]')
    ok(inp.count() == 1, 'opening Transmission shows the text box')
    inp.fill(''); inp.type('zeta reticuli'); pg.keyboard.press(' ')
    t2 = J("S.tracks[1].inst.text")
    ok(t2 == 'zeta reticuli ' and J("typeof playing==='undefined'||!playing"), 'typing goes into the text and keys (Space) stay in the box', t2)
    # the web engine plays nothing (and says so once)
    u = J("(()=>{ensureCtx();const r=synth0(ctx,S.tracks[1].inst,ctx.destination,60,ctx.currentTime,.2,.8);const h=voiceOn(S.tracks[1],60,.8);if(h&&h.off)h.off();return[r===undefined,!!(h&&h.off),as4Warned]})()")
    ok(u == [True, True, True], 'the web engine stays silent and shows the 421Thalamus note once', u)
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
        R2("UI.as4View='plain';runCommand('inst.acen.add');S.tracks[1].inst.text='hello';renderFx()"); p2.wait_for_timeout(1200)
        path = os.path.join(OUT, 'as4_c1_%s.png' % mode); el = p2.query_selector('#fxin .as4d')
        (el or p2).screenshot(path=path); shots.append(path)
        p2.screenshot(path=os.path.join(OUT, 'as4_c1_%s_full.png' % mode)); c2.close()
    ok(all(os.path.exists(x) for x in shots), 'screenshots at 2194x1139 at 1.75x, dark and Light', shots)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
