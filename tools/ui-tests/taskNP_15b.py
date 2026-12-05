#!/usr/bin/env python3
# for: task NP 15b
"""Task NP 15b (lane V): the listening stage in 421Brain. With a stand-in 421Brain that answers 'caps' with listen: the master
   strip's Mono, Swap and Dim, the balance, the DC blocker and the Reference panel's modes go to the engine as 'listen'; bit-perfect
   turns the monitor part off; nothing is sent twice for the same settings; a restarted engine gets them again; an engine without listen and
   421Brain off get nothing.
   python3 tools/ui-tests/taskNP_15b.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPLOG=[];window.NPCAP={ok:true,listen:true};window.NPEV=[];window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},cmd(c,o){NPLOG.push([c,o]);return Promise.resolve(c==='caps'?NPCAP:{ok:true})},on(f){NPEV.push(f);return()=>{}}};
  NBE.ready=true;NBE.on=true"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R("UI.monoChk=false;UI.swapChk=false;UI.bal=0;UI.dcBlock=false;UI.bitPerfect=false;UI.limiter=false;MONDIM=false")
    R(STUB)
    R("ensureCtx()")
    ok(R("typeof npLsSync==='function'&&typeof NPLS==='object'"), 'the block is in the page')
    last = lambda: J("(NPLOG.filter(x=>x[0]==='listen').pop()||[0,null])[1]")
    cnt = lambda: J("NPLOG.filter(x=>x[0]==='listen').length")
    R("monSet()"); pg.wait_for_timeout(200)
    ok(J("NPLOG.some(x=>x[0]==='caps')"), "asks 'caps' once")
    ok(last() == {'mode': 'stereo', 'mono': False, 'swap': False, 'bal': 0, 'dim': False, 'dc': False}, 'plain settings sent', last())
    R("UI.monoChk=true;monSet()"); pg.wait_for_timeout(100)
    ok(last()['mono'] is True and last()['swap'] is False, 'Mono check reaches the engine', last())
    R("UI.monoChk=false;UI.swapChk=true;UI.bal=-40;monSet()"); pg.wait_for_timeout(100)
    ok(last()['swap'] is True and last()['bal'] == -40 and last()['mono'] is False, 'Swap and the balance reach the engine', last())
    R("MONDIM=true;UI.dcBlock=true;monSet()"); pg.wait_for_timeout(100)
    ok(last()['dim'] is True and last()['dc'] is True, 'Dim and the DC blocker reach the engine', last())
    n0 = cnt(); R("monSet();npLsSync()"); pg.wait_for_timeout(100)
    ok(cnt() == n0, 'the same settings are not sent twice', [n0, cnt()])
    R("ftrMode('side')"); pg.wait_for_timeout(150)
    ok(last()['mode'] == 'side', "the Reference panel's Side mode reaches the engine", last())
    R("ftrMode('small')"); pg.wait_for_timeout(150)
    ok(last()['mode'] == 'small', 'Small speaker reaches the engine', last())
    R("UI.bitPerfect=true;monSet()"); pg.wait_for_timeout(100)
    ok(last() == {'mode': 'small', 'mono': False, 'swap': False, 'bal': 0, 'dim': False, 'dc': False}, "bit-perfect output: the monitor part off, the panel's mode kept", last())
    R("UI.bitPerfect=false;monSet()"); pg.wait_for_timeout(100)
    n1 = cnt(); R("NPEV.forEach(f=>f({ev:'restarted'}))"); pg.wait_for_timeout(900)
    ok(cnt() > n1 and last()['mode'] == 'small', 'a restarted engine gets the settings again', [n1, cnt()])
    R("NPLOG.length=0;NPCAP={ok:true};NPLS.eng=null;UI.monoChk=true;monSet()"); pg.wait_for_timeout(200)
    ok(cnt() == 0, "an engine without 'listen' in 'caps' gets nothing", J("NPLOG"))
    R("NPLOG.length=0;NPCAP={ok:true,listen:true};NPLS.eng=null;NBE.on=false;UI.monoChk=false;monSet()"); pg.wait_for_timeout(700)
    ok(cnt() == 0, '421Brain off: nothing sent')
    R("ftrMode('stereo');UI.monoChk=false;UI.swapChk=false;UI.bal=0;UI.dcBlock=false;MONDIM=false;monSet()")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
