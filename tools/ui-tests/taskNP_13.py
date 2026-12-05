#!/usr/bin/env python3
# for: task NP 13
"""Task NP 13 (lane V): the Sing Synth's microphone in 421Brain. With a stand-in 421Brain: an engine without 'caps' (older):
   nothing changes (the Sing Synth track is not monitored, the tracker frames go as cc 102/103); an engine with instIn: a
   Listening Sing Synth track goes in the monitor list as In with Settings' channels, the cc frames stop while the engine hears it;
   not Listening, another instrument, 421Brain off: not monitored; a refused monitor list: the cc frames come back; audio tracks'
   monitoring is unchanged.
   python3 tools/ui-tests/taskNP_13.py"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPC=[];window.NPL=[];window.NPCAPS=null;window.NPMOK=true;const NPAPI={live(o){NPL.push(o)},
  cmd(c,o){NPC.push([c,JSON.parse(JSON.stringify(o||{}))]);if(c==='caps')return Promise.resolve(NPCAPS?{ok:true,instIn:true}:{ok:false,error:'unknown command'});return Promise.resolve({ok:true})},
  monitor(o){NPC.push(['monitor',JSON.parse(JSON.stringify(o))]);return Promise.resolve(NPMOK?{ok:true,monitoring:o.tracks.length,latencyMs:9}:{ok:false,error:'the input runs at 44100 Hz'})},
  on(f){return()=>{}},project(scene,bufs){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=NPAPI;NBE.ready=true;NBE.on=true"""
FRAME = "[0,60.3,60,60,-20,.5,.4,.1,1]"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Voice', 'preset': 'acid', 'clips': []}, {'name': 'Bass', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    ok(R("typeof npViWant==='function'&&typeof NPVI==='object'&&typeof npViCaps==='function'"), 'the block is there (npViWant, npViCaps, NPVI)')
    R("""(()=>{const t=S.tracks[0];t.inst=Object.assign({},t.inst,{preset:'vxsyn'});window.NVT=t;
      VXS.live={t,node:{port:{postMessage(){}}},nodes:[],trace:[]};UI.inMon=false;NPVI.at=0;NPVI.caps=null;return true})()""")
    tid = J("String(NVT.id)")
    # (1) an older engine: no 'caps'
    R("npViCaps()"); pg.wait_for_timeout(200)
    ok(J("NPVI.caps") is False and any(c[0] == 'caps' for c in J("NPC")), "an older engine (no 'caps'): asked once, not able", J("NPVI.caps"))
    ok(J("nbMonMode(NVT)") == 'off', 'older engine: the Sing Synth track is not monitored')
    R("NPL.length=0;vxnSend(NVT,%s)" % FRAME)
    ok([x.get('p') for x in J("NPL")] == [102, 103], 'older engine: the tracker frames go as cc 102/103', J("NPL"))
    # (2) an engine with instIn
    R("NPCAPS=true;window.audiolabDesktop.nativeEngine=Object.assign({},window.audiolabDesktop.nativeEngine);NPVI.at=0;npViCaps()"); pg.wait_for_timeout(300)
    ok(J("NPVI.caps") is True, "an engine with instIn: 'caps' says so")
    ok(J("nbMonMode(NVT)") == 'in', 'a Listening Sing Synth track is monitored as In')
    R("UI.inCh='r';NPC.length=0;nbMonSync(true)"); pg.wait_for_timeout(300)
    mon = [c[1] for c in J("NPC") if c[0] == 'monitor']
    ok(mon and any(x['id'] == tid and x['mode'] == 'in' and x['ch'] == [1] for x in mon[-1]['tracks']), 'the monitor list holds it, with Settings\' input channel', mon[-1:] if mon else None)
    ok(J("NBMO.ids.has(%s)" % json.dumps(tid)), 'the engine hears it (NBMO)')
    R("NPL.length=0;vxnSend(NVT,%s)" % FRAME)
    ok(J("NPL") == [], 'while the engine hears it the cc frames stop')
    ok(J("nbMonMode(S.tracks[1])") == 'off', 'another instrument track: not monitored')
    R("UI.inMon=true;S.tracks[1].kind='audio';S.tracks[1].arm=true")
    ok(J("nbMonMode(S.tracks[1])") == 'in', 'an armed audio track with Input monitoring: In, as before')
    R("S.tracks[1].kind='inst';S.tracks[1].arm=false;UI.inMon=false")
    # (3) a refused monitor list: the cc frames come back
    R("NPMOK=false;NPC.length=0;nbMonSync(true)"); pg.wait_for_timeout(300)
    R("NPL.length=0;vxnSend(NVT,%s)" % FRAME)
    ok(not J("NBMO.ids.has(%s)" % json.dumps(tid)) and [x.get('p') for x in J("NPL")] == [102, 103], 'a refused monitor list: the cc frames come back')
    R("NPMOK=true")
    # (4) Listen off, 421Brain off
    R("const _v=VXS.live;VXS.live=null;window.NPV0=_v")
    ok(J("nbMonMode(NVT)") == 'off', 'not Listening: not monitored')
    R("VXS.live=NPV0;NBE.on=false")
    ok(J("nbMonMode(NVT)") == 'off' and J("NPVI.caps") is None, '421Brain off: not monitored, asks again next time')
    R("NBE.on=true;NVT.inst.preset='acid'")
    ok(J("nbMonMode(NVT)") == 'off', 'another instrument while Listen is somehow set: not monitored')
    R("NVT.inst.preset='vxsyn';VXS.live=null;NBE.on=false")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l and '421Brain' not in l and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
