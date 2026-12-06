#!/usr/bin/env python3
# for: task NP 28
"""Task NP 28 (lane V): a MIDI keyboard's keys reach 421Thalamus without waiting for the page. A stand-in shell (the listening
   window of desktop/lt-midi.js: takes the page's {npMidiPort:true} port, acknowledges each setting with its inputs, and sends a
   key straight to the stand-in engine when the setting names the port and a track); the page then gets the same key through its
   own Web MIDI and must not send it again, while still showing and recording it. Also: before the acknowledgement the page sends
   it itself; a learned note, MIDI learn, UI.npFast=false, the engine gone or an older shell (no audiolabNpMidi): the page's path.
   python3 tools/ui-tests/taskNP_28.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPL=[];window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={
  live(o){NPL.push(['page',o])},cmd(c,o){return Promise.resolve({ok:true})},project(){return Promise.resolve({ok:true})},on(f){return()=>{}}};
window.SH={port:null,cfg:null,mute:false,held:new Map(),n:0};
window.addEventListener('message',e=>{if(e.data&&e.data.npMidiPort===true&&e.ports&&e.ports[0]){SH.n++;SH.port=e.ports[0];SH.port.onmessage=ev=>{const d=ev.data||{};
  if(d.cfg){SH.cfg=d.cfg;if(!SH.mute)SH.port.postMessage({ack:d.cfg.v,ins:['NP Keys']})}};SH.port.start()}});
window.SHkey=(b)=>{const c=SH.cfg;if(!c||!c.ports.includes('NP Keys'))return;const s=b[0]&0xf0,k=b[1];
  if(s===0x90&&b[2]>0){if(!c.tracks.length||c.learn||c.blk.includes(k))return;for(const n of c.tracks)NPL.push(['shell',{n,t:'on',p:Math.max(0,k-24),v:b[2]/127}]);SH.held.set(k,c.tracks.slice());SH.port.postMessage({np:b,n:1})}
  else if(s===0x80||s===0x90){const ns=SH.held.get(k);SH.held.delete(k);if(ns)for(const n of ns)NPL.push(['shell',{n,t:'off',p:Math.max(0,k-24)}])}};"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    M = lambda *x: pg.evaluate("a=>FAKEMIDI.msg('NP Keys',a)", list(x))
    def key(*x):   # the keyboard: the shell's listening window first, then the page's own Web MIDI
        pg.evaluate("a=>SHkey(a)", list(x)); M(*x); pg.wait_for_timeout(40)
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Keys', 'preset': 'pad', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB); R("window.audiolabLtMidi=true;NBE.on=false;NBE.ready=false")
    ok(R("typeof npFmEval==='function'&&typeof NPFM==='object'&&typeof LT_HOOKS.npNotes==='function'"), 'the block is in the page')
    R("ensureCtx()"); R("ctx.resume()")
    R("(()=>{const t=S.tracks.find(t=>t.inst);t.arm=true;selTrack&&selTrack(t)})()"); R('ctlStart()'); pg.wait_for_timeout(300)
    pg.evaluate("()=>FAKEMIDI.plug('NP Keys')"); pg.wait_for_timeout(600)
    tid = str(J("S.tracks.find(t=>t.inst).id"))
    # an older shell (no audiolabNpMidi), engine on: no port, the page sends the key (NP 27)
    R("NBE.on=true;NBE.ready=true"); pg.wait_for_timeout(1500)
    ok(J("SH.n") == 0 and not J("NPFM.port"), 'an older shell: no port is made', J("LT_HOOKS.npNotes()"))
    R("NPL.length=0"); key(0x90, 60, 100); key(0x80, 60, 0)
    ok([x[0] for x in J("NPL")] == ['page', 'page'], 'an older shell: the page sends the key and key-up as before', J("NPL"))
    # the new shell
    R("window.audiolabNpMidi=true"); pg.wait_for_timeout(1500)
    ok(J("SH.n") == 1 and J("SH.cfg&&SH.cfg.tracks") == [tid] and 'NP Keys' in J("SH.cfg.ports"), 'the new shell gets one port naming the armed track and the keyboard', J("SH.cfg"))
    ok(J("LT_HOOKS.npNotes().acked"), 'the setting is acknowledged', J("LT_HOOKS.npNotes()"))
    R("NPL.length=0"); n0 = J("NPFM.skip")
    key(0x90, 62, 100)
    L = J("NPL")
    ok(L == [['shell', {'n': tid, 't': 'on', 'p': 38, 'v': 100 / 127}]], 'the key goes from the shell only (the page does not send it again)', L)
    ok(J("NPFM.skip") == n0 + 1 and J("LIVE.has('m62')"), 'the page still holds the key (display, recording)', J("[...LIVE.keys()]"))
    key(0x80, 62, 0)
    ok(J("NPL.filter(x=>x[0]==='page').length") == 0 and J("NPL.filter(x=>x[0]==='shell'&&x[1].t==='off').length") == 1 and not J("LIVE.has('m62')"), 'the key-up too, from the shell only', J("NPL"))
    # pitch bend and the sustain pedal still go from the page
    R("NPL.length=0"); M(0xE0, 0, 96); M(0xB0, 64, 127); M(0xB0, 64, 0); pg.wait_for_timeout(60)
    P = [x[1] for x in J("NPL") if x[0] == 'page']
    ok(any(x['t'] == 'bend' for x in P) and any(x['t'] == 'cc' and x['p'] == 64 for x in P), 'pitch bend and the sustain pedal still go from the page', P)
    # a note learned to a control: the shell leaves it, the page's controller layer takes it
    R("(()=>{const st=ctlG();st.maps.push({id:'mnp',dev:'*',type:'note',ch:0,num:70,target:'master.vol',min:0,max:1,take:'jump',enc:'abs',fb:false});ctlDirty();npFmEval();return 1})()"); pg.wait_for_timeout(200)
    ok(70 in J("SH.cfg.blk"), 'the learned note is named to the shell', J("SH.cfg.blk"))
    R("NPL.length=0"); key(0x90, 70, 100); key(0x80, 70, 0)
    ok(not [x for x in J("NPL") if x[1].get('t') == 'on'], 'a learned note is not played by either', J("NPL"))
    R("(()=>{const st=ctlG();st.maps=st.maps.filter(m=>m.id!=='mnp');ctlDirty();npFmEval();return 1})()")
    # before the acknowledgement: the page sends it itself
    R("SH.mute=true;UI.ctlScope=UI.ctlScope;NPFM.sent='';npFmEval()"); pg.wait_for_timeout(100)
    ok(not J("LT_HOOKS.npNotes().acked"), 'a setting not yet acknowledged', J("LT_HOOKS.npNotes()"))
    R("NPL.length=0;SH.cfg=null"); key(0x90, 64, 100); key(0x80, 64, 0)
    ok([x[0] for x in J("NPL")] == ['page', 'page'], 'not acknowledged: the page sends the key itself (never lost)', J("NPL"))
    R("SH.mute=false;NPFM.sent='';npFmEval()"); pg.wait_for_timeout(100)
    # UI.npFast=false: the shell is told no tracks; the page sends
    R("UI.npFast=false;npFmEval()"); pg.wait_for_timeout(100)
    ok(J("SH.cfg.tracks") == [], 'UI.npFast=false: the shell is told no tracks', J("SH.cfg"))
    R("NPL.length=0"); key(0x90, 65, 100); key(0x80, 65, 0)
    ok([x[0] for x in J("NPL")] == ['page', 'page'], 'UI.npFast=false: the page sends the key', J("NPL"))
    R("delete UI.npFast;npFmEval()"); pg.wait_for_timeout(100)
    ok(J("SH.cfg.tracks") == [tid], 'back on', J("SH.cfg"))
    # the engine goes: no tracks, nothing to the engine
    R("NBE.on=false;NBE.ready=false;npFmEval()"); pg.wait_for_timeout(100)
    ok(J("SH.cfg.tracks") == [], 'engine gone: the shell is told no tracks', J("SH.cfg"))
    R("NPL.length=0"); key(0x90, 67, 100); key(0x80, 67, 0)
    ok(not J("NPL"), 'engine gone: nothing goes to the engine', J("NPL"))
    ok(J("SH.n") == 1, 'one port for the whole session', J("SH.n"))
    bad = [l for l in logs if 'pageerror' in l]
    ok(not bad, 'no page errors', bad)
    b.close()
print('%d/%d' % (N[0] - len(FAIL), N[0]))
sys.exit(1 if FAIL else 0)
