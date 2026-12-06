#!/usr/bin/env python3
# for: task NP 27
"""Task NP 27 (lane V): a MIDI keyboard plays 421Thalamus's instrument. With the shell's fast MIDI notes offered (audiolabLtMidi),
   a plain MIDI keyboard and an armed instrument track: engine off, lane J's fast path takes the track (as before); a stand-in
   421Thalamus comes up: within the 1 s check the fast path steps aside (why '421Thalamus'), a key and the sustain pedal from the
   keyboard go to the engine as live messages; UI.npFast=false or the engine gone: the fast path takes the track again.
   python3 tools/ui-tests/taskNP_27.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPL=[];window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={
  live(o){NPL.push(['live',o])},cmd(c,o){return Promise.resolve({ok:true})},project(){return Promise.resolve({ok:true})},on(f){return()=>{}}};"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    M = lambda *x: pg.evaluate("a=>FAKEMIDI.msg('NP Keys',a)", list(x))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Keys', 'preset': 'pad', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB); R("window.audiolabLtMidi=true;NBE.on=false;NBE.ready=false")
    ok(R("typeof npLfTakes==='function'&&typeof NPLF==='object'"), 'the block is in the page')
    R("ensureCtx()"); R("ctx.resume()")
    R("(()=>{const t=S.tracks.find(t=>t.inst);t.arm=true;selTrack&&selTrack(t)})()"); R('ctlStart()'); pg.wait_for_timeout(300)
    pg.evaluate("()=>FAKEMIDI.plug('NP Keys')"); pg.wait_for_timeout(600)
    tid = J("S.tracks.find(t=>t.inst).id")
    kind = J("(()=>{const t=S.tracks.find(t=>t.inst);const k=ltFastKind(t);return k?(k==='kit'?'kit':k[1]):null})()")
    ok(kind is not None, 'engine off: the track is one lane J fast-plays', kind)
    R("voiceOn(S.tracks.find(t=>t.inst),48,.01).off(true)")
    for i in range(20):
        R("ltFastEval()"); pg.wait_for_timeout(300)
        if J("LTF.tgt.has(S.tracks.find(t=>t.inst).id)"): break
    ok(J("LTF.tgt.has(S.tracks.find(t=>t.inst).id)"), 'engine off: the fast path takes the armed track (as before)', J("LT_HOOKS.fastNotes()"))
    # the engine comes up: the 1 s check lets the fast path step aside
    R("NPL.length=0;NBE.on=true;NBE.ready=true"); pg.wait_for_timeout(2500)
    ok(not J("LTF.tgt.has(S.tracks.find(t=>t.inst).id)"), 'engine on: the fast path steps aside within the 1 s check', J("LT_HOOKS.fastNotes()"))
    ok(J("LTF.why.get(S.tracks.find(t=>t.inst).id)") == '421Thalamus', "LT_HOOKS.fastNotes names it '421Thalamus'", J("[...LTF.why]"))
    R("LTF.from=null;LTF.ins=new Set(['NP Keys'])")
    M(0x90, 60, 100); pg.wait_for_timeout(60); M(0xB0, 64, 127); pg.wait_for_timeout(60); M(0x80, 60, 0); pg.wait_for_timeout(60); M(0xB0, 64, 0); pg.wait_for_timeout(60)
    L = [x[1] for x in J("NPL") if x[0] == 'live']
    on = [x for x in L if x.get('t') == 'on']
    ok(len(on) == 1 and on[0]['n'] == str(tid), 'a key from the keyboard goes to 421Thalamus', L)
    ok(any(x.get('t') == 'off' for x in L), 'the key-up goes too', L)
    ok(any(x.get('t') == 'cc' and x.get('p') == 64 for x in L), 'the sustain pedal goes too', L)
    # UI.npFast=false: lane J's fast path as before
    R("UI.npFast=false"); pg.wait_for_timeout(2500)
    ok(J("LTF.tgt.has(S.tracks.find(t=>t.inst).id)"), 'UI.npFast=false: the fast path takes the track again', J("LT_HOOKS.fastNotes()"))
    R("LTF.ins=new Set(['NP Keys']);NPL.length=0"); M(0x90, 60, 100); pg.wait_for_timeout(60); M(0x80, 60, 0); pg.wait_for_timeout(60)
    ok(not [x for x in J("NPL") if x[0] == 'live' and x[1].get('t') == 'on'], 'UI.npFast=false (the old way): the key never reaches 421Thalamus (the web worklet plays it)', J("NPL"))
    R("delete UI.npFast"); pg.wait_for_timeout(2500)
    ok(not J("LTF.tgt.has(S.tracks.find(t=>t.inst).id)"), 'back on: it steps aside again')
    # the engine goes: the fast path comes back
    R("NBE.on=false;NBE.ready=false"); pg.wait_for_timeout(2500)
    for i in range(10):
        if J("LTF.tgt.has(S.tracks.find(t=>t.inst).id)"): break
        R("ltFastEval()"); pg.wait_for_timeout(300)
    ok(J("LTF.tgt.has(S.tracks.find(t=>t.inst).id)"), 'engine gone: the fast path takes the track again')
    R("NPL.length=0"); M(0x90, 62, 100); pg.wait_for_timeout(60); M(0x80, 62, 0); pg.wait_for_timeout(60)
    ok(not [x for x in J("NPL") if x[0] == 'live'], 'engine gone: nothing goes to the engine')
    bad = [l for l in logs if 'pageerror' in l]
    ok(not bad, 'no page errors', bad)
    b.close()
print('%d/%d' % (N[0] - len(FAIL), N[0]))
sys.exit(1 if FAIL else 0)
