#!/usr/bin/env python3
# for: task NP 18
"""Task NP 18 (lane V): the safety limiter's ceiling in 421Brain. With a stand-in 421Brain: the ceiling (Settings > Audio) goes
   to the engine with the listening settings as "ceil"; a new ceiling is sent; the limiter off or bit-perfect output send none;
   the web engine's limiter curve is unchanged.
   python3 tools/ui-tests/taskNP_18.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPLOG=[];window.NPCAP={ok:true,listen:true,listenCeil:true};window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},cmd(c,o){NPLOG.push([c,o]);return Promise.resolve(c==='caps'?NPCAP:{ok:true})},on(f){return()=>{}}};
  NBE.ready=true;NBE.on=true"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R("UI.monoChk=false;UI.swapChk=false;UI.bal=0;UI.dcBlock=false;UI.bitPerfect=false;UI.limiter=true;UI.ceil=-1;MONDIM=false")
    R(STUB)
    R("ensureCtx()")
    ok(R("typeof npClWant==='function'&&typeof NPCL==='object'"), 'the block is in the page')
    last = lambda: J("(NPLOG.filter(x=>x[0]==='listen').pop()||[0,null])[1]")
    R("monSet()"); pg.wait_for_timeout(250)
    ok((last() or {}).get('ceil') == -1, 'the default ceiling (-1 dBFS) reaches the engine', last())
    c0 = J("Array.from(limiter.curve.slice(0,8))")
    R("UI.ceil=-6;$('#ceilSel').value='-6';$('#ceilSel').onchange({target:$('#ceilSel')})"); pg.wait_for_timeout(150)
    ok((last() or {}).get('ceil') == -6, 'a new ceiling from Settings reaches the engine', last())
    ok(J("Array.from(limiter.curve.slice(0,8))") != c0, "the web engine's limiter follows the ceiling as before")
    R("UI.limiter=false;routeMaster()"); pg.wait_for_timeout(800)
    ok(last() is not None and 'ceil' not in last(), 'the limiter switched off: no ceiling sent (within half a second)', last())
    R("UI.limiter=true;monSet()"); pg.wait_for_timeout(150)
    ok((last() or {}).get('ceil') == -6, 'switched on again: the ceiling is back', last())
    R("UI.bitPerfect=true;monSet()"); pg.wait_for_timeout(150)
    ok(last() is not None and 'ceil' not in last(), 'bit-perfect output: no ceiling', last())
    R("UI.bitPerfect=false;UI.ceil=-1;$('#ceilSel').value='-1';monSet()"); pg.wait_for_timeout(150)
    ok(J("npClWant()") == -1 and (last() or {}).get('ceil') == -1, 'back to the default', last())
    R("UI.ceil='x'"); ok(J("npClWant()") == -1, 'a broken value falls back to -1 dBFS'); R("UI.ceil=-1")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
