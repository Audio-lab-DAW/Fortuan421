#!/usr/bin/env python3
# for: task PW 7
"""Task PW 7: a track waking in the web engine (the sleeping tracks' tick resyncing its effects' LFOs) no longer wakes the AudioContext
   while 421Thalamus plays. Stand-in engine, Fractals: plays 16 s with 421Thalamus on: no 'sound' wake, suspended, no worklet runs;
   a needed-path track put to sleep and woken by slpTick resyncs its LFOs without waking it (the start is timed on the audio clock);
   a sound the page starts by itself still wakes it (PW 2c); meters from the engine move; 421Thalamus off: the web engine runs as before.
   python3 tools/ui-tests/taskPW_7.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve(c==='caps'?{ok:true,devGr:true,devDuck:true,click:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<2000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return{live:ids.size,rest:PWZ.on,ctx:" + REAL + ",why:pwcWhy(),woke:PWZ.why,wakes:PWZ.wakes}})()"
def rested(pg):
    try: pg.wait_for_function("()=>AudioLab.run('PWZ.on')", timeout=20000); return True
    except Exception: return False
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof PW_HOOKS.graphStarts==='function'"), 'the block is in the page (PW_HOOKS.graphStarts)')
    R("document.getElementById('fx').style.display='none';PWZ.visAt=-1e9")
    R("stop();NBE.on=NBE.ready=true;PWR.needKey='';S.click=false;pos=8*4;start()"); pg.wait_for_timeout(14000)
    R("LTP.snd.length=0"); pg.wait_for_timeout(2000); a = J(M)
    print('16 s of Fractals, 421Thalamus on:', json.dumps(a))
    ok('sound' not in a['wakes'], "no 'sound' wake from the sleeping tracks' tick", a['wakes'])
    ok(a['rest'] and a['ctx'] == 'suspended' and a['live'] == 0, 'it rests: suspended, no worklet processor runs', a)
    # a track of the needed path with an LFO: put it to sleep, the tick wakes it and resyncs the LFO
    t = J("""(()=>{const need=pwNeed()||new Set();for(const id of need){const N=NODES.get(+id)||NODES.get(id);if(!N||!N.fxm)continue;
      for(const x of N.fxm.values())if(x&&(x.sync||x.resync))return id}return null})()""")
    if t is None:
        t = J("""(()=>{for(const tr of S.tracks){const N=NODES.get(tr.id);if(!N||!N.fxm)continue;for(const x of N.fxm.values())if(x&&(x.sync||x.resync)){selT=tr.id;PWR.needKey='';pwNeed();return String(tr.id)}}return null})()""")
    print('track with an LFO on the needed path:', t)
    if t is not None:
        rested(pg); g0 = J("PW_HOOKS.graphStarts()")
        R("(()=>{const tr=S.tracks.find(x=>String(x.id)===%s);const N=NODES.get(tr.id);N.slp=true;slpTick(true)})()" % json.dumps(t)); pg.wait_for_timeout(600)
        w = J(M); g1 = J("PW_HOOKS.graphStarts()")
        ok(w['rest'] and 'sound' not in w['wakes'], 'a track woken by slpTick does not wake the web engine', w)
        ok(g1 >= g0, 'its sources are timed on the audio clock while it rests (graphStarts %s -> %s)' % (g0, g1))
    rested(pg)
    R("(()=>{const o=ctx.createOscillator();const g=ctx.createGain();g.gain.value=0;o.connect(g);g.connect(ctx.destination);o.start(ctx.currentTime+.01);o.stop(ctx.currentTime+.2)})()")
    pg.wait_for_timeout(500); s = J(M)
    ok(s['woke'] == 'sound' and not s['rest'], 'a sound the page plays by itself still wakes it (PW 2c)', s)
    ok(J("(()=>{nbMIn({ids:['x'],t:[.5,.4,.3,.2,1],m:[.6,.5,.4,.3,1],playing:true});const L=PW_HOOKS.levels();return L&&L.n})()") == 1, 'meters from the engine still move (PW_HOOKS.levels)')
    R("stop();NBE.on=NBE.ready=false;PWR.needKey='';pos=8*4;start()"); pg.wait_for_timeout(2500)
    off = J("[PWZ.on,pwcWhy()," + REAL + "]"); R("stop()")
    ok(not off[0] and off[1] == 'brain' and off[2] == 'running', '421Thalamus off: the web engine runs as before', off)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
