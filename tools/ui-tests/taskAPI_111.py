#!/usr/bin/env python3
# for: task API-111
"""Task API-111: a track's 'Read automation' switch (t.read) with 421Thalamus on (a stand-in engine): Read off takes that track's lanes
   (its devices, its fader and its sends) out of the list the engine gets and sends the list again; Read on puts them back; other tracks
   keep theirs; the engine is told the plain knob values again (no value stuck where the lane left it).
   python3 tools/ui-tests/taskAPI_111.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.APSENT=[];const APIE={live(){},cmd(c,a){APSENT.push([c,a]);return Promise.resolve({ok:true,lanes:0})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}, {'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600); R(STUB)
    R("(()=>{const [a,c]=S.tracks;a.fx=[mkFx('eq')];window.TA=a;window.TB=c;S.pauto=S.pauto||{};"
      "S.pauto['f:'+a.id+':'+a.fx[0].id+':out']=[{b:0,v:.5},{b:4,v:.8}];S.pauto['t:'+a.id+':vol']=[{b:0,v:.5},{b:4,v:.9}];S.pauto['t:'+c.id+':vol']=[{b:0,v:.2},{b:4,v:.7}];changed(false)})()")
    LN = "nbAutoList().map(o=>o.k+'@'+(o.n===String(TA.id)?'A':o.n===String(TB.id)?'B':o.n)).sort()"
    ok(J(LN) == ['fx@A', 'vol@A', 'vol@B'], 'Read on: both tracks send their lanes', J(LN))
    R("TA.read=false;changed(false)")
    ok(J(LN) == ['vol@B'], "Read off on Pad: only Lead's lane goes to the engine", J(LN))
    R("NBA.busy=false;NBA.t=0;APSENT.length=0;nbAutoSync()"); pg.wait_for_timeout(300)
    sent = J("APSENT.filter(x=>x[0]==='auto').map(x=>JSON.parse(x[1].list).length)")
    ok(sent == [1], 'switching Read off sends the shorter list at the next check', sent)
    ok(J("Object.keys(NBP.vals).length") == 0, 'and the knob values are sent again in full (nothing stays where a lane left it)', J("Object.keys(NBP.vals).length"))
    R("TA.read=true;changed(false);NBA.busy=false;NBA.t=0;APSENT.length=0;nbAutoSync()"); pg.wait_for_timeout(300)
    sent = J("APSENT.filter(x=>x[0]==='auto').map(x=>JSON.parse(x[1].list).length)")
    ok(J(LN) == ['fx@A', 'vol@A', 'vol@B'] and sent == [3], 'Read on again: all three lanes sent', [J(LN), sent])
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
