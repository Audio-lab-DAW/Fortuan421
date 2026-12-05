#!/usr/bin/env python3
# for: task NP 19
"""Task NP 19 (lane V): script devices (XT-EX6) in 421Brain. With a stand-in 421Brain: a script effect on a track goes to the engine
   as its device "xs" (the program as numbers c, the knob values v, rs), in the full and the lite scene and on the master; a knob
   turn changes only v and goes by the live knob path; another script changes the structure (nbSkel); Reset safety raises rs and
   sends it; a block device still goes as "xu"; the project keeps its device; engine off: nothing is sent.
   python3 tools/ui-tests/taskNP_19.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
EX = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'extension-lab', 'examples')
CLIP = open(os.path.join(EX, 'clip.alscript'), encoding='utf-8').read()
CRUSH = open(os.path.join(EX, 'crush.alscript'), encoding='utf-8').read()
STUB = """window.NPLOG=[];window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},cmd(c,o){NPLOG.push([c,o]);return Promise.resolve({ok:true})},on(){return()=>{}}};
  NBE.ready=true;NBE.on=true"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Gtr', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    R("ensureCtx()")
    ok(R("typeof npXsGen==='function'&&typeof NP_XS==='object'"), 'the block is in the page')
    ty = J("xtuAdd(xtScWrap(%s,'clip.alscript'),true)" % json.dumps(CLIP))
    ok(isinstance(ty, str) and ty.startswith('xu_'), 'the Soft clip script is in My devices', ty)
    ty0 = J("XT_HOOKS.userDevices.newDevice()")
    R("const t=S.tracks[0];t.fx.push(mkFx(%s));t.fx.push(mkFx(%s));t.fx.push(mkFx('delay'));S.mfx=S.mfx||[];S.mfx.push(mkFx(%s));changed()" % (json.dumps(ty), json.dumps(ty0), json.dumps(ty)))
    fx = J("nbScene().scene.nodes[0].fx")
    e = fx[0] if fx else {}
    p = e.get('p', {})
    ok(e.get('type') == 'xs' and p.get('xu') == ty, 'the track\'s script device goes as the engine\'s "xs"', {k: e.get(k) for k in ('type', 'id')})
    ok(p.get('v') == [12, 4000, 100] and p.get('rs') == 0, 'its knob values (Drive 12, Tone 4000, Mix 100) and rs', p.get('v'))
    c = json.loads(p.get('c') or '{}')
    ok(c.get('np') == 3 and c.get('nv') == 7 and all(isinstance(x, int) for x in c.get('s', [None])) and 30 in c.get('s', []) and 9 in c.get('s', []) and 10 in c.get('s', []),
       'the program: numbers only, calls (tanh, max), out0 and out1 set', {k: c.get(k) for k in ('nv', 'np')})
    ok(len(fx) == 3 and fx[1]['type'] == 'xu' and fx[2]['type'] == 'delay', 'a block device (Warm echo) still goes as "xu", the Echo is untouched', [x['type'] for x in fx])
    ok(J("nbScene().scene.masterFx.map(x=>x.type)")[-1] == 'xs', 'a script device on the master goes too')
    ok(J("nbScene(true).scene.nodes[0].fx[0].type") == 'xs', 'the lite scene (knob check) too')
    ok(J("S.tracks[0].fx[0].type") == ty, 'the project itself keeps its device')
    R("NBP.skLite=nbSkel(nbScene(true).scene);NBP.vals=nbVals(nbScene(true).scene);NBP.busy=false;NPLOG.length=0;S.tracks[0].fx[0].p.drive=20;nbKnobs()")
    pg.wait_for_timeout(300)
    sent = J("NPLOG.filter(x=>x[0]==='params').map(x=>JSON.parse(x[1].list)).flat().filter(e=>e.k==='fx'&&e.i===0)")
    ok(sent and sent[-1]['p']['v'] == [20, 4000, 100], 'Drive 20: the knob path sends v [20, 4000, 100] (no reload)', sent and sent[-1]['p']['v'])
    ok(J("nbSkel(nbScene(true).scene)===NBP.skLite"), 'a knob turn keeps the structure')
    sk0 = R("nbSkel(nbScene(true).scene)")
    ty2 = J("xtuAdd(xtScWrap(%s,'crush.alscript'),true)" % json.dumps(CRUSH))
    R("S.tracks[0].fx[0]=mkFx(%s)" % json.dumps(ty2))
    ok(R("nbSkel(nbScene(true).scene)") != sk0 and J("nbScene().scene.nodes[0].fx[0].type") == 'xs', 'another script: the structure changes (the whole project goes again)')
    R("NPLOG.length=0;NBP.vals=nbVals(nbScene(true).scene);NBP.skLite=nbSkel(nbScene(true).scene);NACT[%s].rst(S.tracks[0].fx[0])" % json.dumps(ty2))
    pg.wait_for_timeout(300)
    rs = J("nbScene().scene.nodes[0].fx[0].p.rs")
    sent = J("NPLOG.filter(x=>x[0]==='params').map(x=>JSON.parse(x[1].list)).flat().filter(e=>e.k==='fx'&&e.i===0)")
    ok(rs == 1 and sent and sent[-1]['p']['rs'] == 1, 'Reset safety: rs goes up and is sent to the engine', [rs, sent and sent[-1]['p'].get('rs')])
    ok(J("npXsGen('name Bad\\nsample:\\n  out0 = ;\\n')") == '', 'a script that does not compile is not converted (left out as before)')
    R("NBE.on=false;NPLOG.length=0;S.tracks[0].fx[0].p.bits=4;nbKnobs()")
    pg.wait_for_timeout(200)
    ok(J("NPLOG.length") == 0, 'engine off: nothing is sent')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
