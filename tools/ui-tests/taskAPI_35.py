#!/usr/bin/env python3
# for: v0.904 (task API-35; API 7 Dec: no index.html commit names API-35, so the gate skipped this test)
"""Task API 35: the follow side's in-step checks see 421Thalamus's measured shift (NPMC.D) on top of the output latency;
   what they start (ftF39Go) sees the plain latency; engine off: unchanged.
   python3 tools/ui-tests/taskAPI_35.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPLOG=[];window.NPW={lag:.037,wait:0,n:0};window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},
  cmd(c,o){NPLOG.push([c,o]);if(c==='where'){NPW.n++;const h=play.on?npMcWebSec(performance.now())-NPW.lag:null;
    return NPW.wait?new Promise(r=>setTimeout(()=>r({ok:true,playing:play.on,heard:h}),NPW.wait)):Promise.resolve({ok:true,playing:play.on,heard:h})}
  return Promise.resolve({ok:true})},on(f){return()=>{}}};
window.NPSENT=[];CTL.acc={outputs:new Map([['fake',{name:'Fake clock',state:'connected',send(b,t){NPSENT.push([Array.from(b),t])}}]]),inputs:new Map()};"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Keys', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    R("ensureCtx()")
    ok(R("typeof api35With==='function'&&typeof API35==='object'"), 'the block is in the page')
    PROBE = "(()=>{const o=ctx.outputLatency||ctx.baseLatency||0;let seen=null,go=null;const G=ftF39Go;ftF39Go=function(){go=ctx.outputLatency||ctx.baseLatency||0};" \
            "try{api35With(function(){seen=ctx.outputLatency||ctx.baseLatency||0;ftF39Go(0)},null,[])}finally{ftF39Go=G}" \
            "return{o,seen,go,after:ctx.outputLatency||ctx.baseLatency||0,own:Object.getOwnPropertyDescriptor(ctx,'outputLatency')?1:0,same:ftF39Go===G}})()"
    R("NBE.on=false;NBE.ready=false;ftF39Set('co',['Fake clock']);start()")
    pg.wait_for_timeout(500)
    p0 = J(PROBE)
    ok(p0['seen'] == p0['o'] and J("API35.n") == 0, 'engine off: the checks see the plain latency', p0)
    R("stop()")
    pg.wait_for_timeout(200)
    R("NBE.on=true;NBE.ready=true;start()")
    pg.wait_for_timeout(1500)
    D = J("NPMC.D")
    ok(D is not None and abs(D - .037) < .004, 'the shift is measured (37 ms)', D)
    p1 = J(PROBE)
    ok(abs(p1['seen'] - (p1['o'] + D)) < 1e-9, 'engine on: the checks see latency plus the shift', [p1, D])
    ok(p1['go'] == p1['o'], 'what they start (ftF39Go) sees the plain latency', p1)
    ok(p1['after'] == p1['o'] and p1['own'] == 0 and p1['same'], 'afterwards the plain latency and functions are back', p1)
    # a real time code chase: the leader at our heard position (web latency + shift) stays in step, no restart
    R("FT39.i.mtPlay=true;FT39.i.mtBad=0;window.__go=0;{const g=ftF39Go;window.__G=g;ftF39Go=function(){__go++;return g.apply(this,arguments)}}")
    R("ftF39Set('fp',true)")
    for i in range(3):
        R("(()=>{const our=secOf(curBeat())-(ctx.outputLatency||ctx.baseLatency||0)-(ftF39Cfg().ofs||0)/1000-NPMC.D-.1;ftF39Chase(our+.1,performance.now(),{h:0,m:0,s:0,f:0})})()")
    ok(J("__go") == 0, 'a leader at the heard position: no restart', J("FT39.i.mtBad"))
    R("ftF39Go=__G")
    R("stop()")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
