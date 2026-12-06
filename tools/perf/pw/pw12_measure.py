#!/usr/bin/env python3
"""Task PW 12 measurement: Fractals, stand-in 421Thalamus, stopped and resting, then the audio engine restarts (restartAudio(true):
   Auto buffer, Settings, the watchdog). Sampled every 250 ms for 12 s: share of the time the new web AudioContext really runs,
   wakes, why, and which sources the restart started that PW 9 watched as page sounds. Then the same while playing.
   python3 tools/perf/pw/pw12_measure.py [index.html]"""
import sys, os, json
U = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../ui-tests')
src = open(os.path.join(U, 'taskFT_F14a.py'), encoding='utf-8').read()
sys.argv = [sys.argv[0], sys.argv[1] if len(sys.argv) > 1 else 'index.html', '/tmp']
sys.path.insert(0, U); sys.path.insert(0, os.path.join(U, '../test-songs'))
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = open(os.path.join(U, 'taskPW_9.py'), encoding='utf-8').read().split('STUB = """')[1].split('"""')[0]
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
def run(sync, playing):
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    R("S.loop=true;S.click=false;UI.countIn=false;NBE.on=NBE.ready=true;PWR.needKey='';PWI.hold=800;pos=32")
    if playing: R("PWP.g=performance.now();start()")
    pg.wait_for_timeout(6000)
    before = {'resting': J("PWZ.on"), 'real': J(REAL)}
    R("window.__pw12=[];{const P=AudioScheduledSourceNode.prototype,f=P.start;P.start=function(){if(!PWZ.ins)window.__pw12.push(this.constructor.name+(this.loop?'/loop':''));return f.apply(this,arguments)}}")
    w0 = J("JSON.stringify(PWZ.wakes)")
    R("restartAudio(true)")
    n = 48; runs = 0; whys = {}
    for i in range(n):
        pg.wait_for_timeout(250)
        if J(REAL) == 'running': runs += 1
        w = J("PWI.why||pwcWhy()"); whys[w] = whys.get(w, 0) + 1
    out = {'playing': playing, 'before': before, 'running_s_of_12': runs / 4, 'whys': whys, 'wakes_before': json.loads(w0), 'wakes_after': J('PWZ.wakes'),
           'unwatched_starts': J('window.__pw12'), 'playOn': J('play.on'), 'errors': [l for l in logs if 'rror' in l][:3]}
    print(json.dumps(out)); R("stop()"); b.close()
with sync_playwright() as sync:
    run(sync, False); run(sync, True)
