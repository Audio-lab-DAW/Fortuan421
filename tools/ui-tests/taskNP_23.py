#!/usr/bin/env python3
# for: task NP 23
"""Task NP 23 (lane V): live MPE in 421Thalamus. With a stand-in 421Thalamus (records every 'mpe' and 'live' message, answers
   'caps' with mpe) and a fake MPE controller: MPE on, a member-channel note goes out as {t:'on', c} (not a plain live key), its
   bend in semitones and its pressure follow on the same channel, the key-up ends it; the scene carries "npmpe" on built-in
   instrument tracks while MPE is on, not on VST3, not when MPE is off; MPE off or an engine without mpe: plain live keys as
   before; channel 1 (the zone's master) stays a plain key.
   python3 tools/ui-tests/taskNP_23.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPL=[];window.NPC={mpe:true};window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={
  live(o){NPL.push(['live',o])},mpe(o){NPL.push(['mpe',o])},
  cmd(c,o){if(c==='caps')return Promise.resolve({ok:true,mpe:NPC.mpe});return Promise.resolve({ok:true})},
  project(){return Promise.resolve({ok:true})},on(f){return()=>{}}};"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    M = lambda *x: pg.evaluate("a=>FAKEMIDI.msg('Fake MPE',a)", list(x))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Keys', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    R("ensureCtx()")
    ok(R("typeof npMpScene==='function'&&typeof NPMP==='object'"), 'the block is in the page')
    R("(()=>{const t=S.tracks.find(t=>t.inst);t.arm=true;selTrack&&selTrack(t)})()"); R('ctlStart()'); pg.wait_for_timeout(300)
    pg.evaluate("()=>FAKEMIDI.plug('Fake MPE')"); pg.wait_for_timeout(600)
    # engine off: nothing goes to the engine
    R("NBE.on=false;NBE.ready=false;ftmpSet(true)")
    M(0x92, 60, 100); pg.wait_for_timeout(60); M(0x82, 60, 0); pg.wait_for_timeout(60)
    ok(J("NPL.length") == 0, 'engine off: nothing is sent to 421Thalamus (web path)')
    # engine on, MPE on: caps asked once, then member-channel notes as 'mpe'
    R("NBE.on=true;NBE.ready=true;NPMP.caps=null;npMpCaps()"); pg.wait_for_timeout(100)
    ok(J("NPMP.caps") is True, "the engine's caps are asked (mpe)")
    tid = J("String(S.tracks.find(t=>t.inst).id)")
    R("NPL.length=0")
    M(0x92, 60, 100); pg.wait_for_timeout(60)
    L = J("NPL")
    ok(len(L) == 1 and L[0][0] == 'mpe' and L[0][1]['t'] == 'on' and L[0][1]['c'] == 2 and L[0][1]['n'] == tid, 'a note on channel 3 goes out as mpe on, channel 2 (0-based)', L)
    M(0xE2, 0, 96); pg.wait_for_timeout(40)   # +half of the 48 semitone range
    M(0xD2, 64); pg.wait_for_timeout(40)
    L = J("NPL")
    bend = [x[1] for x in L if x[0] == 'mpe' and x[1]['t'] == 'bend']
    press = [x[1] for x in L if x[0] == 'mpe' and x[1]['t'] == 'press']
    ok(bend and bend[-1]['c'] == 2 and abs(bend[-1]['v'] - 24) < .1, 'its bend follows in semitones on its channel', bend)
    ok(press and press[-1]['c'] == 2 and abs(press[-1]['v'] - 64 / 127) < 1e-6, 'its pressure follows (0..1) on its channel', press)
    ok(not any(x[0] == 'live' for x in L), 'no plain live key or bend for it', [x for x in L if x[0] == 'live'])
    M(0x82, 60, 0); pg.wait_for_timeout(60)
    L = J("NPL")
    ok(L[-1][0] == 'mpe' and L[-1][1]['t'] == 'off' and L[-1][1]['c'] == 2 and L[-1][1]['p'] == L[0][1]['p'], 'the key-up ends it on its channel', L[-1])
    # two fingers: two channels
    R("NPL.length=0"); M(0x93, 64, 90); M(0x94, 67, 90); pg.wait_for_timeout(60); M(0x83, 64, 0); M(0x84, 67, 0); pg.wait_for_timeout(60)
    ons = [x[1]['c'] for x in J("NPL") if x[0] == 'mpe' and x[1]['t'] == 'on']
    ok(ons == [3, 4], 'two fingers, two channels', ons)
    # channel 1 (the zone's master): a plain live key
    R("NPL.length=0"); M(0x90, 62, 90); pg.wait_for_timeout(60); M(0x80, 62, 0); pg.wait_for_timeout(60)
    L = J("NPL")
    ok(L and all(x[0] == 'live' for x in L) and L[0][1]['t'] == 'on', 'channel 1 stays a plain live key', L)
    # the scene: npmpe on the instrument track while MPE is on
    sc = J("nbScene().scene.nodes.map(n=>[n.id,n.npmpe||0,n.inst&&n.inst.preset])")
    ok(any(x[0] == tid and x[1] == 6 for x in sc), 'the scene gives the track 6 live lanes while MPE is on', sc)
    lite = J("nbScene(true).scene.nodes.filter(n=>n.npmpe).length")
    ok(lite >= 1, 'the knob check scene says the same (no false reload)', lite)
    vst = J("(()=>{const sc={nodes:[{id:'x',inst:{preset:'vst3'}}]};const t={id:'x',inst:{preset:'vst3'}};S.tracks.push(t);try{npMpScene(sc)}finally{S.tracks.pop()}return sc.nodes[0].npmpe||0})()")
    ok(vst == 0, 'not on a VST3 instrument')
    # MPE off: no lanes, plain live keys
    R("ftmpSet(false);NPL.length=0")
    ok(J("nbScene().scene.nodes.filter(n=>n.npmpe).length") == 0, 'MPE off: no lanes in the scene')
    M(0x92, 60, 100); pg.wait_for_timeout(60); M(0x82, 60, 0); pg.wait_for_timeout(60)
    L = J("NPL")
    ok(L and all(x[0] == 'live' for x in L), 'MPE off: a plain live key as before', L)
    # an older engine (caps without mpe): plain live keys, no lanes
    R("ftmpSet(true);NPC.mpe=false;NPMP.caps=null;npMpCaps()"); pg.wait_for_timeout(100)
    R("NPL.length=0"); M(0x92, 60, 100); pg.wait_for_timeout(60); M(0x82, 60, 0); pg.wait_for_timeout(60)
    L = J("NPL")
    ok(L and all(x[0] == 'live' for x in L), 'an engine without mpe: plain live keys', L)
    ok(J("nbScene().scene.nodes.filter(n=>n.npmpe).length") == 0, 'an engine without mpe: no lanes in the scene')
    R("ftmpSet(false);NBE.on=false;NBE.ready=false")
    bad = [l for l in logs if 'Fortuan 4:2:1 live MPE' in l or 'pageerror' in l]
    ok(not bad, 'no errors', bad)
    b.close()
print('\n%d/%d passed' % (N[0] - len(FAIL), N[0]))
sys.exit(1 if FAIL else 0)
