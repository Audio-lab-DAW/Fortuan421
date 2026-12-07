#!/usr/bin/env python3
# for: task API-110
"""Task API-110: a track's Trim, Width/Mono and Phase reach the stand-in 421Thalamus scene as a 'util' device after its devices (the same values
   the web engine's mxUtilOff uses), a trim move keeps the scene's structure (it goes through the fast value path), 'Effects off' (fxByp)
   leaves only MIDI effects and drops that track's device automation lanes, and everything back to normal gives the plain scene again.
   python3 tools/ui-tests/taskAPI_110.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
FX = "(lite=>{const n=nbScene(!!lite).scene.nodes.find(n=>n.id===String(T0.id));return n.fx.map(f=>[f.type,f.type==='util'?f.p:null])})"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': [{'start': 0, 'len': 2, 'notes': [{'p': 48, 's': 0, 'l': 1, 'v': .8}]}]}]})
    pg.wait_for_timeout(600); R(STUB)
    R("(()=>{const t=S.tracks[0];const m=mkFx('mutil');t.fx=[m,mkFx('eq')];window.T0=t;S.pauto=S.pauto||{};S.pauto['f:'+t.id+':'+t.fx[1].id+':out']=[{b:0,v:.5},{b:4,v:.8}];changed(false)})()")
    ok(J(FX + "(0)") == [['mutil', None], ['eq', None]], 'a plain track: no extra device', J(FX + "(0)"))
    na = J("nbAutoList().filter(o=>o.n===String(T0.id)&&o.k==='fx').length")
    ok(na == 1, 'the EQ automation lane goes to the engine', na)
    R("T0.trim=-6;T0.phase=true;T0.width=50;changed(false)")
    ok(J(FX + "(0)") == [['mutil', None], ['eq', None], ['util', {'gain': -6, 'width': 50, 'phl': True, 'phr': True}]], 'Trim -6, Phase and Width 50 reach the scene as a util after the devices', J(FX + "(0)"))
    ok(J(FX + "(1)") == J(FX + "(0)"), 'the quick (lite) scene has the same util')
    sk = R("nbSkel(nbScene(true).scene)"); p1 = J("nbVals(nbScene(true).scene)")
    R("T0.trim=-3;changed(false)")
    ok(R("nbSkel(nbScene(true).scene)") == sk, 'a trim move keeps the structure (no reload)')
    d = J("(()=>{const o=NBP.vals;NBP.vals=%s;const L=nbDiff(nbVals(nbScene(true).scene));NBP.vals=o;return L})()" % json.dumps(p1))
    ok(any(x.get('k') == 'fx' and x.get('i') == 2 and x['p'].get('gain') == -3 for x in d), 'the trim move goes to the engine as a value change of the util', d)
    R("T0.width=0;T0.phase=false;T0.trim=0;changed(false)")
    ok(J(FX + "(0)")[-1] == ['util', {'gain': 0, 'width': 0, 'phl': False, 'phr': False}], 'Mono (width 0) alone still sends the util', J(FX + "(0)"))
    R("T0.width=100;changed(false)")
    ok(J(FX + "(0)") == [['mutil', None], ['eq', None]], 'all back to normal: no util', J(FX + "(0)"))
    R("T0.fxByp=true;changed(false)")
    ok(J(FX + "(0)") == [['mutil', None]], "'Effects off' leaves only the MIDI effect", J(FX + "(0)"))
    ok(J("nbAutoList().filter(o=>o.n===String(T0.id)&&o.k==='fx').length") == 0, "'Effects off': the EQ's automation lane waits")
    R("T0.fxByp=false;changed(false)")
    ok(J(FX + "(0)") == [['mutil', None], ['eq', None]] and J("nbAutoList().filter(o=>o.n===String(T0.id)&&o.k==='fx').length") == 1, "effects back on: the EQ and its lane again")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
