#!/usr/bin/env python3
"""Task PW 11 measurement: Fractals, stand-in 421Thalamus, playing and resting, then Stop by the Play button (pointerdown + click),
   sampled every 100 ms for 5 s: share of the time the web AudioContext really runs, wakes, live worklet processors.
   python3 tools/perf/pw/pw11_measure.py [index.html]"""
import sys, os, json
U = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../ui-tests')
src = open(os.path.join(U, 'taskFT_F14a.py'), encoding='utf-8').read()
sys.argv = [sys.argv[0], sys.argv[1] if len(sys.argv) > 1 else 'index.html', '/tmp']
sys.path.insert(0, U); sys.path.insert(0, os.path.join(U, '../test-songs'))
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = open(os.path.join(U, 'taskPW_9.py'), encoding='utf-8').read().split('STUB = """')[1].split('"""')[0]
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
LIVE = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<1000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return ids.size})()"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    R("S.loop=false;S.click=false;UI.countIn=false;NBE.on=NBE.ready=true;PWR.needKey='';PWI.hold=800;pos=32;start()"); pg.wait_for_timeout(1500); R("stop()")
    pg.wait_for_timeout(5000)
    R("PWI.hold=5000;pos=32;PWP.g=performance.now();start()"); pg.wait_for_timeout(2500)
    print('playing: resting', J("PWZ.on"), J(REAL))
    w0 = J("Object.values(PWZ.wakes).reduce((a,b)=>a+b,0)")
    R("{const el=document.getElementById('bPlay');const r=el.getBoundingClientRect();el.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true,button:0,clientX:r.x+3,clientY:r.y+3}));el.click()}")
    run = 0; live = 0; S = 50
    for i in range(S):
        pg.wait_for_timeout(100)
        if J(REAL) == 'running': run += 1
        if i % 5 == 4: live = max(live, J(LIVE))
    w1 = J("Object.values(PWZ.wakes).reduce((a,b)=>a+b,0)")
    print(json.dumps({'stopped': not J('play.on'), 'running_share': run / S, 'running_s': run / 10, 'wakes': w1 - w0, 'max_live_processors': live, 'wakes_by': J('PWZ.wakes'), 'play': J("PW_HOOKS.stop?PW_HOOKS.stop():null")}))
    R("stop()"); b.close()
