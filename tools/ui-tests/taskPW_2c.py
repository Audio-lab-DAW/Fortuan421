#!/usr/bin/env python3
# for: task PW 2c
"""Task PW 2c: the web engine's AudioContext is suspended while 421Brain plays. Stand-in 421Brain, Fractals:
   421Brain on and playing: the context rests (really suspended), no worklet processor runs, the playhead keeps moving at the
   right speed; Stop: running again, the transport's clock is the audio clock again; the click, UI.pwSusp=false and 421Brain off:
   it never rests; a preview, an offline render: it wakes; meters from the engine still move.
   python3 tools/ui-tests/taskPW_2c.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve({ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    HIDE = "document.getElementById('fx').style.display='none';PWZ.visAt=-1e9"
    SHOW = "document.getElementById('fx').style.display='';PWZ.visAt=-1e9"
    ok(R("typeof pwWake==='function'&&typeof PW_HOOKS.resting==='function'"), 'the block is in the page (pwWake, PW_HOOKS.resting)')
    plain = J("(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return'&&!(t.fx||[]).some(f=>f.p&&f.p.src!=null||/^(comp|limit|ott|mband|duck|gate|eq)$/.test(f.type)))||S.tracks.find(t=>t.inst)||{}).id")
    M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<%d);const ids=new Set();let ms=0;for(const x of L)for(const i in x.t){ids.add(i);ms+=x.t[i]}return{live:ids.size,ms:Math.round(ms),lines:L.length,rest:PWZ.on,ctx:" + REAL + ",why:pwcWhy()}})()"
    def meas(sec=3.0):
        R("LTP.snd.length=0"); pg.wait_for_timeout(int(sec * 1000)); return J(M % int(sec * 1000))
    sel = "selT=" + json.dumps(plain) + ";PWR.needKey='';S.click=false"
    R("stop();NBE.on=NBE.ready=true;UI.pwSusp=false;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(2500)
    pre = meas()
    R("delete UI.pwSusp;" + HIDE); pg.wait_for_timeout(1500)
    b0 = J("[curDisp(),performance.now()]"); on = meas(); b1 = J("[curDisp(),performance.now()]")
    rate = (b1[0] - b0[0]) / ((b1[1] - b0[1]) / 1000) * 60 / J("S.bpm")
    print('421Brain on, PW 2c off:', json.dumps(pre)); print('421Brain on, resting  :', json.dumps(on), 'speed', round(rate, 3))
    ok(on['rest'] and on['ctx'] == 'suspended', '421Brain on and playing: the AudioContext rests (really suspended)', on)
    ok(on['live'] == 0 and on['ms'] == 0 and pre['live'] > 0, 'no worklet processor runs while it rests', [pre['live'], on['live'], pre['ms'], on['ms']])
    ok(abs(rate - 1) < .05 and J("ctx.state") == 'running', 'the playhead moves at the song\'s speed; pages see a running engine', rate)
    st = J("(()=>{const t=curDisp();UI.pwStop=false;stop();UI.pwStop=true;return[PWZ.on," + REAL + ",Object.prototype.hasOwnProperty.call(ctx,'currentTime'),PWZ.wakes.stop||0]})()")
    pg.wait_for_timeout(300)
    ok(not st[0] and not st[2] and st[3] >= 1 and J(REAL) == 'running', 'Stop: it wakes, the audio clock is the clock again', st)
    a0 = J("ctx.currentTime"); pg.wait_for_timeout(500); a1 = J("ctx.currentTime")
    ok(a1 - a0 > .3, 'the real audio clock runs after the wake', [a0, a1])
    # a wake in the middle of a playback: the playhead does not jump
    R(sel + ";pos=8*4;start()"); pg.wait_for_timeout(2500)
    j = J("(()=>{const w0=pwcWhy(),r=PWZ.on,a=curDisp();pwWake('test');const b=curDisp();return[r,a,b,PWZ.on,w0,PWZ.wakes]})()")
    ok(j[0] and abs(j[2] - j[1]) < .05 and not j[3], 'a wake while playing: the playhead does not jump', j)
    pg.wait_for_timeout(3800)
    ok(J("PWZ.on"), 'it rests again 3 s after a wake', J("pwStat()"))
    pv = J("(()=>{const s=ctx.createBufferSource();s.buffer=ctx.createBuffer(2,4800,ctx.sampleRate);s.connect(ctx.destination);s.start(ctx.currentTime);return[PWZ.on,PWZ.wakes.sound||0," + REAL + "]})()")
    ok(not pv[0] and pv[1] >= 1, 'a sound the page starts itself (a preview) wakes it', pv)
    pg.wait_for_timeout(3800)
    of = J("(()=>{const r=PWZ.on,oc=new OfflineAudioContext(2,48000,48000),x=pwcMapT(.5),y=pwcMapT(PWZ.v0+3)-pwcCT();oc.startRendering();return[r,PWZ.on,x,y]})()")
    ok(of[0] and of[1] and of[2] == .5 and abs(of[3] - 3) > .5, 'an offline render (the overview, a freeze) needs no wake; its own times are not moved', of)
    R("stop()"); pg.wait_for_timeout(3200)
    R("S.click=true;UI.clickPlay=true;" + sel.replace(';S.click=false', '') + ";pos=8*4;start()"); pg.wait_for_timeout(3500)
    ck = J("[PWZ.on,pwcWhy()]"); R("stop();S.click=false"); pg.wait_for_timeout(300)
    ok(not ck[0] and ck[1] == 'click', 'the click on: it keeps running', ck)
    R("NBE.on=NBE.ready=false;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(3000)
    off = J("[PWZ.on,pwcWhy()," + REAL + "]"); R("stop()"); pg.wait_for_timeout(300)
    ok(not off[0] and off[1] == 'brain' and off[2] == 'running', '421Brain off: the web engine runs as before', off)
    pg.wait_for_timeout(3500)
    R("NBE.on=NBE.ready=true;selT='__m';PWR.needKey='';pos=8*4;start()"); pg.wait_for_timeout(3000)
    ms = J("[PWZ.on,pwcWhy()]"); R("stop();NBE.on=NBE.ready=false"); pg.wait_for_timeout(300)
    ok(not ms[0] and ms[1] == 'master', 'the master selected: it keeps running (its displays read the web engine)', ms)
    R(SHOW + ";NBE.on=NBE.ready=true;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(1500)
    dv = J("(()=>{const t=trkById(" + json.dumps(plain) + ");t.fx.push({id:'pwc_t',type:'comp',on:true,p:{}});PWR.needKey='';PWZ.visAt=-1e9;const r=pwcWhy();t.fx.pop();return[r,document.getElementById('fx').getClientRects().length>0]})()")
    R("stop();NBE.on=NBE.ready=false;" + HIDE); pg.wait_for_timeout(300)
    ok(dv[0] == 'display' or not dv[1], 'the devices panel showing a Compressor of the selected track: it keeps running (until PW 3)', dv)
    mp = J("(()=>{PWZ.on=true;PWZ.v0=pwcCT()+2;PWZ.p0=performance.now();const t=pwcMapT(PWZ.v0+.5);PWZ.on=false;return t-pwcCT()})()")
    ok(abs(mp - .5) < .05, 'parameter times while resting map onto the audio clock', mp)
    lv = J("(()=>{NBE.on=true;nbMIn({ids:['" + str(plain) + "'],t:[.5,.4,.3,.2,1],m:[.6,.5,.4,.3,1],playing:true});const L=PW_HOOKS.levels();NBE.on=false;return L&&L.n})()")
    ok(lv == 1, 'meters from the engine still move (PW_HOOKS.levels)', lv)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
