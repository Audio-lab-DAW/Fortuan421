#!/usr/bin/env python3
# for: task NP 25
"""Task NP 25 (lane V): the Voice device's Live in 421Thalamus. With a stand-in engine: an engine without voiceIn: nothing
   changes (a Live Voice's track is not monitored, 'monitor' as before); with voiceIn: the track goes in the list as "add" with the
   Voice's own input channel and mic gain, the list goes through 'vxin' (not 'monitor'), the engine hears it (NBMO), the web
   Voice's own output goes to 0 and comes back when Live stops or 421Thalamus is off; a gain change resends; Live off: back to
   NB's 'monitor'; a Voice switched off or on the master: not monitored; an audio track that is In already stays In; a refused
   'vxin': nothing heard, the web Voice's output stays.
   python3 tools/ui-tests/taskNP_25.py"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPC=[];window.NPCAPS=false;window.NPMOK=true;const NPAPI={live(o){},
  cmd(c,o){NPC.push([c,JSON.parse(JSON.stringify(o||{}))]);if(c==='caps')return Promise.resolve({ok:true,instIn:true,voiceIn:NPCAPS||undefined});
    if(c==='vxin'){const n=JSON.parse(o.tracks).length;return Promise.resolve(NPMOK?{ok:true,monitoring:n,latencyMs:11}:{ok:false,error:'the input runs at 44100 Hz'})}
    if(c==='devices')return Promise.resolve({ok:true,devices:[]});return Promise.resolve({ok:true})},
  monitor(o){NPC.push(['monitor',JSON.parse(JSON.stringify(o))]);return Promise.resolve({ok:true,monitoring:o.tracks.length,latencyMs:9})},
  on(f){return()=>{}},project(scene,bufs){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=NPAPI;NBE.ready=true;NBE.on=true;
  window.NPG=[];window.NPX={out:{context:{currentTime:0},gain:{setTargetAtTime(v){NPG.push(v)}}}};vxXOf=f=>f&&f.id==='vxA'?NPX:null"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Keys', 'preset': 'acid', 'clips': []}, {'name': 'Bass', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    ok(R("typeof npVoWant==='function'&&typeof NPVO==='object'&&typeof npVoSync==='function'&&typeof npVoOut==='function'"), 'the block is there (npVoWant, npVoSync, npVoOut, NPVO)')
    R("""(()=>{const t=S.tracks[0];const f={type:'voice',id:'vxA',on:true,p:{_id:'vxA',inCh:'2',mg:.5}};t.fx=(t.fx||[]).concat([f]);window.NVT=t;window.NVF=f;
      VXLIVE.set('vxA',{st:null,src:null,sp:null,g:null,X:null});UI.inMon=false;NPVO.at=0;NPVO.caps=null;return true})()""")
    tid = J("String(NVT.id)")
    # (1) an engine without voiceIn
    R("npVoCaps()"); pg.wait_for_timeout(200)
    ok(J("NPVO.caps") is False and any(c[0] == 'caps' for c in J("NPC")), "an engine without voiceIn: asked once, not able", J("NPVO.caps"))
    ok(J("nbMonMode(NVT)") == 'off', "without voiceIn a Live Voice's track is not monitored")
    R("NPC.length=0;nbMonSync(true)"); pg.wait_for_timeout(300)
    ok(not any(c[0] == 'vxin' for c in J("NPC")), "without voiceIn nothing goes through 'vxin'")
    # (2) an engine with voiceIn
    R("NPCAPS=true;window.audiolabDesktop.nativeEngine=Object.assign({},window.audiolabDesktop.nativeEngine);NPVO.at=0;npVoCaps()"); pg.wait_for_timeout(300)
    ok(J("NPVO.caps") is True, "an engine with voiceIn: 'caps' says so")
    ok(J("nbMonMode(NVT)") == 'add', 'a Live Voice\'s track is monitored as "add"')
    R("NPC.length=0;NPG.length=0;nbMonSync(true)"); pg.wait_for_timeout(400)
    vx = [c[1] for c in J("NPC") if c[0] == 'vxin']; mon = [c for c in J("NPC") if c[0] == 'monitor']
    lst = json.loads(vx[-1]['tracks']) if vx else []
    ok(vx and not mon and any(x['id'] == tid and x['mode'] == 'add' and x['ch'] == [1] and abs(x['gain'] - .5) < 1e-9 for x in lst), "the list goes through 'vxin' with the Voice's channel 2 and mic gain 0.5 (no 'monitor')", lst)
    ok(J("NBMO.ids.has(%s)" % json.dumps(tid)) and J("NPVO.ids.has(%s)" % json.dumps(tid)), 'the engine hears it (NBMO, NPVO)')
    ok(J("NPVO.mu.has(NPX)") and J("NPG").count(1) == 0, "the web Voice's own output goes to 0 (nothing plays twice)", J("NPG"))
    R("NPC.length=0;nbMonSync(false)"); pg.wait_for_timeout(300)
    # task QA 27: only the monitor lists count; 'status', 'twobuf' and 'played' are other lanes' timers that may fall in the 300 ms
    nc = [c for c in J("NPC") if c[0] in ('vxin', 'monitor')]; ok(not nc, 'nothing changed: nothing sent again', nc)
    R("NVF.p.mg=1.5;NPC.length=0;nbMonSync(false)"); pg.wait_for_timeout(300)
    vx = [c[1] for c in J("NPC") if c[0] == 'vxin']
    ok(vx and abs(json.loads(vx[-1]['tracks'])[0]['gain'] - 1.5) < 1e-9, 'a mic gain change is sent again', vx[-1:] if vx else None)
    R("UI.inMon=true;S.tracks[1].kind='audio';S.tracks[1].arm=true")
    ok(J("nbMonMode(S.tracks[1])") == 'in', 'an armed audio track with Input monitoring: In, as before')
    R("NPC.length=0;nbMonSync(false)"); pg.wait_for_timeout(300)
    vx = [c[1] for c in J("NPC") if c[0] == 'vxin']
    modes = sorted(x['mode'] for x in json.loads(vx[-1]['tracks'])) if vx else []
    ok(modes == ['add', 'in'], "beside it, the In track goes in the same 'vxin' list", modes)
    R("S.tracks[1].kind='inst';S.tracks[1].arm=false;UI.inMon=false")
    # (3) Voice off, master
    R("NVF.on=false")
    ok(J("nbMonMode(NVT)") == 'off', 'a Voice switched off: not monitored')
    R("NVF.on=true")
    ok(J("npVoFx(typeof MSTO!=='undefined'?MSTO:null)") is None, "the master's Voice is not monitored")
    # (4) Live off: back to 'monitor', the web output comes back
    R("VXLIVE.delete('vxA');NPC.length=0;NPG.length=0;nbMonSync(false)"); pg.wait_for_timeout(400)
    ok(J("nbMonMode(NVT)") == 'off' and any(c[0] == 'monitor' for c in J("NPC")) and not any(c[0] == 'vxin' for c in J("NPC")), "Live off: NB's 'monitor' again", J("NPC"))
    ok(J("NPVO.ids.size") == 0 and J("NPG") == [1], "the web Voice's output comes back", J("NPG"))
    # (5) a refused 'vxin'
    R("VXLIVE.set('vxA',{});NPMOK=false;NPC.length=0;NPG.length=0;nbMonSync(true)"); pg.wait_for_timeout(400)
    ok(not J("NBMO.ids.has(%s)" % json.dumps(tid)) and J("NPVO.ids.size") == 0 and J("NPG") == [], "a refused 'vxin': nothing heard, the web Voice's output stays")
    # (6) 421Thalamus off restores the web output
    R("NPMOK=true;nbMonSync(true)"); pg.wait_for_timeout(400)
    ok(J("NPG") == [0], 'accepted again: the web output at 0')
    R("NBE.on=false;NPG.length=0;npVoOut()")
    ok(J("NPG") == [1] and J("nbMonMode(NVT)") == 'off', '421Thalamus off: the web Voice plays again, not monitored', J("NPG"))
    R("VXLIVE.delete('vxA')")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l and '421Brain' not in l and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
