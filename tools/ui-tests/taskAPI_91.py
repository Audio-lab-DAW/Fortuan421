#!/usr/bin/env python3
# for: v0.907 (task API-91)
"""Task API-91: Quasar and Proxima Centauri tracks in a song with a Black Hole return. retNew('bhole', Quasar) gives Quasar
   a send at 0.5, Proxima gets one by hand: the stand-in 421Thalamus scene has both sends into the return, which carries
   the Black Hole and feeds the master. Their MIDI clips reach the full scene with every note; mute and solo silence the
   right nodes (the return stays audible under solo); a send at 0 with no lane drops out; no console errors.
   python3 tools/ui-tests/taskAPI_91.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
IN = "((to,lite)=>((nbScene(lite).scene.inputs||{})[String(to)]||[]))"
ND = "((id,lite)=>nbScene(lite).scene.nodes.find(n=>n.id===String(id)))"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("window.APQ=qsAdd();window.APA=as4Add();window.APR=retNew('bhole',APQ);APA.sends=APA.sends||{};APA.sends[APR.id]=0.25;"
      "APQ.clips=[{id:rid(),start:0,len:4,notes:[{p:48,s:0,l:1,v:.8},{p:55,s:1,l:1,v:.7},{p:60,s:2,l:2,v:.9}]}];"
      "APA.clips=[{id:rid(),start:4,len:4,notes:[{p:36,s:0,l:4,v:.85}]}];changed(false)")
    sends = J("%s(APR.id,true)" % IN)
    sq = [c for c in sends if c.get('from') == J("String(APQ.id)")]
    sa = [c for c in sends if c.get('from') == J("String(APA.id)")]
    ok(len(sq) == 1 and abs(sq[0].get('send', 0) - 0.5) < 1e-9 and len(sa) == 1 and abs(sa[0].get('send', 0) - 0.25) < 1e-9,
       'both send into the Black Hole return (0.5 and 0.25)', sends)
    ok(J("(()=>{const r=%s(APR.id,true);return !!r&&r.kind==='return'&&(r.fx||[]).some(f=>f.type==='bhole')})()" % ND), 'the return node carries the Black Hole', '')
    ok(J("%s('@master',true).some(c=>c.from===String(APR.id)&&!c.send)" % IN), 'the return feeds the master', '')
    ok(J("%s('@master',true).some(c=>c.from===String(APQ.id))&&%s('@master',true).some(c=>c.from===String(APA.id))" % (IN, IN)), 'the dry paths still go to the master', '')
    cl = J("(()=>{const q=%s(APQ.id,false),a=%s(APA.id,false);return [q&&q.clips&&q.clips.map(c=>[c.s,c.l,c.notes.map(n=>n.p)]),a&&a.clips&&a.clips.map(c=>[c.s,c.l,c.notes.map(n=>n.p)])]})()" % (ND, ND))
    ok(cl[0] == [[0, 4, [48, 55, 60]]] and cl[1] == [[4, 4, [36]]], 'full scene: both clips with every note', cl)
    R("APA.mute=true;changed(false)")
    ok(J("%s(APA.id,true).vol===0&&%s(APQ.id,true).vol>0" % (ND, ND)), 'mute Proxima: only its node goes silent', '')
    R("APA.mute=false;APQ.solo=true;changed(false)")
    ok(J("%s(APA.id,true).vol===0&&%s(APQ.id,true).vol>0&&%s(APR.id,true).vol>0" % (ND, ND, ND)), 'solo Quasar: Proxima silent, Quasar and the return audible', '')
    R("APQ.solo=false;APA.sends[APR.id]=0;changed(false)")
    ok(J("!%s(APR.id,true).some(c=>c.from===String(APA.id))&&%s(APR.id,true).some(c=>c.from===String(APQ.id))" % (IN, IN)), 'a send at 0 drops out, the other stays', '')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
