#!/usr/bin/env python3
# for: task NP 13b
"""Task NP 13b (lane V): the Mouth Kit listens in 421Brain. With a stand-in 421Brain: an engine without vxk in 'caps' (older):
   Listen takes the page's own path (no 'vxk' settings sent, the track not monitored by this block); an engine with vxk: Listen
   opens no microphone, sends the settings (gate, window, examples of 21 features, play), monitors the track as In; the scene's
   Mouth Kit carries npvk; a played hit from the engine lights the pad, counts, and the page plays nothing; a hit for another
   track (play false) is played by the page on that track; teaching hits add taught examples and resend; the level line moves
   the meter; Listen again stops and drops the monitoring.
   python3 tools/ui-tests/taskNP_13b.py"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPC=[];window.NPL=[];window.NPCAPS=null;window.NPF=[];const NPAPI={live(o){NPL.push(o)},
  cmd(c,o){NPC.push([c,JSON.parse(JSON.stringify(o||{}))]);if(c==='caps')return Promise.resolve(NPCAPS?{ok:true,instIn:true,userDev:true,vxk:true}:{ok:true,instIn:true});return Promise.resolve({ok:true})},
  monitor(o){NPC.push(['monitor',JSON.parse(JSON.stringify(o))]);return Promise.resolve({ok:true,monitoring:o.tracks.length,latencyMs:9})},
  on(f){NPF.push(f);return()=>{const i=NPF.indexOf(f);if(i>=0)NPF.splice(i,1)}},project(scene,bufs){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=NPAPI;NBE.ready=true;NBE.on=true;
  window.NPGUM=0;navigator.mediaDevices.getUserMedia=()=>{NPGUM++;return Promise.reject(new Error('no mic in the test'))}"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Beat', 'preset': 'acid', 'clips': []}, {'name': 'Drums', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    ok(R("typeof npVkIn==='function'&&typeof NPVK==='object'&&typeof npVkSend==='function'"), 'the block is there (npVkIn, npVkSend, NPVK)')
    R("""(()=>{const t=S.tracks[0];t.inst=Object.assign({},PRESETS.vxkit,vxkParams('psy'),{preset:'vxkit'});window.NKT=t;UI.vxsHp=1;return true})()""")
    tid = J("String(NKT.id)")
    # (1) an older engine: caps without vxk -> the page's own microphone
    R("vxkListen(NKT)"); pg.wait_for_timeout(400)
    ok(J("NPVK.caps") is False and J("NPGUM") >= 1, "an older engine (no vxk in 'caps'): Listen opens the page's microphone, as before", [J("NPVK.caps"), J("NPGUM")])
    ok(not any(c[0] == 'vxk' for c in J("NPC")) and J("nbMonMode(NKT)") == 'off', 'older engine: no vxk settings, the track is not monitored by this block')
    # (2) an engine with vxk
    R("vxkStop();NPCAPS=true;NPGUM=0;window.audiolabDesktop.nativeEngine=Object.assign({},window.audiolabDesktop.nativeEngine);NPC.length=0")
    R("vxkListen(NKT)"); pg.wait_for_timeout(500)
    ok(J("NPVK.caps") is True and J("!!(VXKT.live&&VXKT.live.np&&VXKT.live.t===NKT)") and J("NPGUM") == 0, 'an engine with vxk: Listening, no page microphone opened')
    vx = [c[1] for c in J("NPC") if c[0] == 'vxk']
    cfg = json.loads(vx[-1]['cfg']) if vx else {}
    ok(vx and vx[-1]['track'] == tid and cfg.get('D') == 20 and cfg.get('thr') == -48 and cfg.get('play') == 1 and cfg.get('teach') == 0 and len(cfg.get('ex', [])) == 24 and all(len(r) == 22 for r in cfg['ex']),
       "the 'vxk' settings: window, gate, play, the 24 built-in examples of 21 features", {k: cfg.get(k) for k in ('D', 'thr', 'play', 'teach', 'lo', 'hi')})
    mon = [c[1] for c in J("NPC") if c[0] == 'monitor']
    ok(J("nbMonMode(NKT)") == 'in' and mon and any(x['id'] == tid and x['mode'] == 'in' for x in mon[-1]['tracks']), 'the Mouth Kit track is in the monitor list as In', mon[-1:] if mon else None)
    sc = J("(()=>{const r=niSmpInst(NKT.inst,null);return r&&r.npvk})()")
    ok(sc == tid, "the scene's Mouth Kit carries npvk (its track id)", sc)
    ok(J("NPF.length") >= 1, 'listening for the engine\'s vxk lines')
    # (3) a played hit
    R("NPL.length=0;NPF.forEach(f=>f({ev:'vxk',n:%s,h:7,pk:-20,ago:25,D:20,cls:'snare',conf:.8,v:.9,played:true}))" % json.dumps(tid))
    h = J("VXKT.live.hits.slice(-1)[0]")
    ok(h and h['cls'] == 'snare' and abs(h['conf'] - .8) < 1e-9 and J("VXKT.live.n") == 1, 'a hit from the engine lights its pad with its confidence and counts', h)
    ok(J("NPL") == [], 'the page plays nothing for a hit the engine played', J("NPL"))
    R("NPF.forEach(f=>f({ev:'vxk',n:%s,m:-30}))" % json.dumps(tid))
    ok(J("VXKT.live.lv") == -30, 'the level line moves the input meter')
    R("NPF.forEach(f=>f({ev:'vxk',n:'other',h:8,pk:-20,ago:5,D:20,cls:'kick',conf:.8,v:.9,played:true}))")
    ok(J("VXKT.live.n") == 1, 'a line for another track is ignored')
    # (4) hits for another track (play false): the page plays them there
    R("NKT.inst.tgt=S.tracks[1].id;NPC.length=0;vxkSend(NKT.inst)"); pg.wait_for_timeout(200)
    vx = [json.loads(c[1]['cfg']) for c in J("NPC") if c[0] == 'vxk']
    ok(vx and vx[-1]['play'] == 0, 'Plays another track: the settings say play 0', vx[-1:] and vx[-1].get('play'))
    R("NPL.length=0;NPF.forEach(f=>f({ev:'vxk',n:%s,h:9,pk:-20,ago:5,D:20,cls:'kick',conf:.9,v:.9,played:false}))" % json.dumps(tid))
    lv = J("NPL")
    ok(any(x.get('t') == 'on' and x.get('p') == 36 and x.get('n') == J("String(S.tracks[1].id)") for x in lv), 'a hit not played by the engine is played by the page on the target track', lv)
    R("NKT.inst.tgt=null")
    # (5) teaching
    R("VXKT.teach={t:NKT,cls:'kick',n:0};vxkSend(NKT.inst)"); pg.wait_for_timeout(100)
    R("NPC.length=0;NPL.length=0;const f=Array.from({length:21},(_, i)=>i/10);NPF.forEach(g=>g({ev:'vxk',n:%s,h:11,pk:-18,ago:30,D:20,fs:{'12':f,'20':f,'30':f}}))" % json.dumps(tid))
    pg.wait_for_timeout(200)
    ok(J("(vxkUser().ex.kick||[]).length") == 1 and any(x.get('t') == 'on' and x.get('p') == 36 for x in J("NPL")), 'a taught hit is kept and its pad plays as a live note')
    vx = [json.loads(c[1]['cfg']) for c in J("NPC") if c[0] == 'vxk']
    ok(vx and vx[-1]['teach'] == 1, 'the settings are sent again while teaching', vx[-1:] and vx[-1].get('teach'))
    R("VXKT.teach=null;vxkUser().ex={};vxkSend(NKT.inst)")
    # (6) Listen again: stop
    R("NPC.length=0;vxkListen(NKT)"); pg.wait_for_timeout(400)
    ok(J("VXKT.live") is None and J("nbMonMode(NKT)") == 'off', 'Listen again stops; the track leaves the monitor list')
    R("NBE.on=false")
    ok(J("(()=>{const r=niSmpInst(NKT.inst,null);return !!(r&&r.npvk)})()") is False, '421Brain off: the scene carries no npvk')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l and '421Brain' not in l and '421Thalamus' not in l and 'microphone' not in l.lower()]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
