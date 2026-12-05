#!/usr/bin/env python3
# for: task NP 20
"""Task NP 20 (lane V): script instruments (XT-EX10) in 421Brain. With a stand-in 421Brain: a track with a script instrument goes to
   the engine as its instrument "xsi" (the program as numbers c, marked inst, its voices, tail and knob ids; the knobs as numbers
   _k0..; _rs), in the full and the lite scene, its clip's notes as before; a knob turn changes only _k1 and goes by the live knob
   path (no reload); another script changes the structure (nbSkel); Reset safety raises _rs and sends it; an ordinary instrument is
   untouched; the project keeps its instrument; engine off: nothing is sent.
   python3 tools/ui-tests/taskNP_20.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
EX = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'extension-lab', 'examples')
BELL = open(os.path.join(EX, 'bell.alscript'), encoding='utf-8').read()
PLUCK = open(os.path.join(EX, 'pluck.alscript'), encoding='utf-8').read()
STUB = """window.NPLOG=[];window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},cmd(c,o){NPLOG.push([c,o]);return Promise.resolve({ok:true})},on(){return()=>{}}};
  NBE.ready=true;NBE.on=true"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    R("ensureCtx()")
    ok(R("typeof npXsiGen==='function'&&typeof NP_XSI==='object'"), 'the block is in the page')
    key = J("XT_HOOKS.userDevices.add(XT_HOOKS.scripts.wrap(%s,'bell.alscript'))" % json.dumps(BELL))
    ok(key == 'xi_user_soft_bell', 'the Soft bell script is an instrument', key)
    R("const t=mkTrack('inst','xi_user_soft_bell','Bell');t.clips=[{start:0,len:4,notes:[{p:60,s:0,l:1,v:.8}]}];S.tracks.push(t);changed(true)")
    nd = J("nbScene().scene.nodes[1]")
    I = nd.get('inst', {})
    ok(I.get('preset') == 'xsi' and I.get('xi') == key, 'the track\'s script instrument goes as the engine\'s "xsi"', {k: I.get(k) for k in ('preset', 'xi')})
    ok(I.get('_k0') == 3 and I.get('_k1') == 2.5 and I.get('_k2') == 70 and I.get('_rs') == 0, 'its knob values (Bright 3, Decay 2.5, Level 70) and _rs', {k: I.get(k) for k in ('_k0', '_k1', '_k2', '_rs')})
    c = json.loads(I.get('c') or '{}')
    ok(c.get('inst') == 1 and c.get('mono') == 1 and c.get('voices') == 8 and c.get('tail') == 2 and c.get('pn') == ['bright', 'decay', 'level']
       and all(isinstance(x, int) for x in c.get('s', [None]) + c.get('i', [])) and 44 in c.get('s', []),
       'the program: numbers only, an instrument (mono, 8 voices, tail 2 s, knob ids), the note\'s values as op 44', {k: c.get(k) for k in ('nv', 'np', 'voices', 'tail')})
    ok(nd.get('clips') and nd['clips'][0]['notes'][0]['p'] == 60, 'its clip\'s notes go as before')
    ok(J("nbScene(true).scene.nodes[1].inst.preset") == 'xsi', 'the lite scene (knob check) too')
    ok(J("nbScene().scene.nodes[0].inst.preset") == 'acid', 'an ordinary instrument is untouched')
    ok(J("S.tracks[1].inst.preset") == key and J("typeof S.tracks[1].inst.xs") == 'string', 'the project itself keeps its instrument and script')
    R("NBP.skLite=nbSkel(nbScene(true).scene);NBP.vals=nbVals(nbScene(true).scene);NBP.busy=false;NPLOG.length=0;S.tracks[1].inst.xv=Object.assign({},S.tracks[1].inst.xv,{decay:4});nbKnobs()")
    pg.wait_for_timeout(300)
    sent = J("NPLOG.filter(x=>x[0]==='params').map(x=>JSON.parse(x[1].list)).flat().filter(e=>e.k==='inst')")
    ok(sent and sent[-1]['p'] == {'_k1': 4}, 'Decay 4: the knob path sends _k1 4 only (no reload)', sent)
    ok(J("nbSkel(nbScene(true).scene)===NBP.skLite"), 'a knob turn keeps the structure')
    sk0 = R("nbSkel(nbScene(true).scene)")
    k2 = J("XT_HOOKS.userDevices.add(XT_HOOKS.scripts.wrap(%s,'pluck.alscript'))" % json.dumps(PLUCK))
    R("S.tracks[1].inst=Object.assign({},S.tracks[1].inst,{preset:%s,xs:PRESETS[%s].xs,xv:Object.assign({},PRESETS[%s].xv)})" % (json.dumps(k2), json.dumps(k2), json.dumps(k2)))
    ok(R("nbSkel(nbScene(true).scene)") != sk0 and J("nbScene().scene.nodes[1].inst.preset") == 'xsi', 'another script: the structure changes (the whole project goes again)')
    R("NPLOG.length=0;NBP.vals=nbVals(nbScene(true).scene);NBP.skLite=nbSkel(nbScene(true).scene);xsiReset(S.tracks[1].inst)")
    pg.wait_for_timeout(300)
    rs = J("nbScene().scene.nodes[1].inst._rs")
    sent = J("NPLOG.filter(x=>x[0]==='params').map(x=>JSON.parse(x[1].list)).flat().filter(e=>e.k==='inst')")
    ok(rs == 1 and sent and sent[-1]['p'].get('_rs') == 1, 'Reset safety: _rs goes up and is sent to the engine', [rs, sent])
    ok(J("npXsiGen('name Bad\\nkind instrument\\nsample:\\n  out0 = ;\\n')") == '', 'a script that does not compile is not converted')
    ok(J("npXsiGen(%s)" % json.dumps(open(os.path.join(EX, 'clip.alscript')).read())) == '', 'an effect script is not converted as an instrument')
    R("NBE.on=false;NPLOG.length=0;S.tracks[1].inst.xv=Object.assign({},S.tracks[1].inst.xv,{damp:10});nbKnobs()")
    pg.wait_for_timeout(200)
    ok(J("NPLOG.length") == 0, 'engine off: nothing is sent')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
