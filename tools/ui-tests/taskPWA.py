#!/usr/bin/env python3
# for: task PWA
"""Task PWA: while 421Thalamus (a stand-in) plays, render ahead renders nothing and the web engine rests; UI.pwaX=false: as before;
   421Thalamus gone while playing (T>W): the web engine runs and plays live; web engine alone: render ahead works as before;
   the loudness map waits 2 s after Stop.   python3 tools/ui-tests/taskPWA.py [index.html]"""
import sys, os, json
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '..', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
CHROME = '/usr/bin/google-chrome' if os.path.exists('/usr/bin/google-chrome') else None
FAIL = []; N = [0]
def ok(c, m, d=''):
    N[0] += 1; print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve(c==='caps'?{ok:true,devGr:true,devDuck:true,click:true,eqSpec:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
with sync_playwright() as p:
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"], **({'executable_path': CHROME} if CHROME else {}))
    pg = b.new_context(viewport={'width': 1600, 'height': 1000}).new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=180000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    ok(R("typeof PWA_HOOKS.stat==='function'&&pwaxOn()"), 'the block is in the page, on by default')
    R(STUB)
    R("UI.lat4=1;UI.ltPlayBuf=128;UI.ltRa=false;UI.countIn=false;S.click=false;S.loop=true;ensureCtx();ctx.resume();const t=S.tracks.find(t=>t.kind==='inst');if(t)selT=t.id;restartAudio(true)")
    pg.wait_for_timeout(1500)
    R("""window.__M={ra:0,map:0,mapAt:0,t0:0,run:0,n:0};
      {const P=OfflineAudioContext.prototype,f=P.startRendering;P.startRendering=function(){const s=new Error().stack||'';if(/ltRaPump/.test(s))__M.ra++;else if(/mapAnalyze/.test(s)){__M.map++;if(!__M.mapAt&&__M.t0)__M.mapAt=performance.now()-__M.t0}return f.apply(this,arguments)}}
      setInterval(()=>{__M.n++;if(ctx&&%s==='running')__M.run++},100)""" % REAL)
    def play(secs, native):
        R("try{stop()}catch(e){};PWI.act=0;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(600)
        R("NBE.on=NBE.ready=%s;PWR.needKey='';PWZ.src.clear();__M.ra=0;__M.run=0;__M.n=0;LT.heavy=false;LT.cur='play';pos=0;PWP.g=performance.now();start()" % ('true' if native else 'false'))
        pg.wait_for_timeout(int(secs * 1000))
        return J("({ra:__M.ra,pct:Math.round(100*__M.run/Math.max(1,__M.n)),rest:PWZ.on,why:pwcWhy(),on:LTRA.on,tracks:LTRA.T.size,play:play.on,st:pwaxStat()})")
    a = play(12, True)
    ok(a['play'] and a['ra'] == 0 and not a['on'] and a['tracks'] == 0, '421Thalamus plays: render ahead renders nothing (was a window every second or so)', a)
    ok(a['rest'] and a['why'] == '' and a['pct'] <= 25, '421Thalamus plays: the web engine rests (context suspended)', a)
    ok(a['st']['raOff'] >= 1, 'pwaxStat counts the Play where render ahead was left off', a['st'])
    # T>W: 421Thalamus goes away while playing
    R("NBE.on=NBE.ready=false;PWR.needKey=''"); pg.wait_for_timeout(1500); c0 = J("curDisp()"); pg.wait_for_timeout(2000)
    f = J("({rest:PWZ.on,ctx:" + REAL + ",play:play.on,c:curDisp(),bpm:S.bpm,why:pwcWhy(),ra:__M.ra})")
    adv = (f['c'] - c0) * 60 / f['bpm']
    ok(not f['rest'] and f['ctx'] == 'running' and f['play'] and f['why'] == 'brain', 'T>W while playing: the web engine runs again and plays', f)
    ok(f['c'] < c0 or 1.5 < adv < 2.8, 'T>W: the transport keeps its clock (2.0 s -> %.2f s)' % adv)
    w = play(8, False)
    ok(w['on'] and w['ra'] >= 2 and w['tracks'] >= 1, 'web engine alone, next Play: render ahead works as before', w)
    R("UI.pwaX=false"); o = play(8, True); R("UI.pwaX=true")
    ok(o['ra'] >= 2 and o['on'], 'UI.pwaX=false: as before (renders beside 421Thalamus)', o)
    # the loudness map after Stop
    R("stop()"); pg.wait_for_timeout(4000)
    R("NBE.on=NBE.ready=true;PWR.needKey='';pos=0;start()"); pg.wait_for_timeout(1500)
    R("try{const t=S.tracks.find(t=>t.kind==='inst');t.vol=(t.vol||.8)*.9;changed(true)}catch(e){}"); pg.wait_for_timeout(3200)
    R("__M.map=0;__M.mapAt=0;__M.t0=performance.now();stop();try{mapAnalyze()}catch(e){}"); pg.wait_for_timeout(1500); m0 = J("[__M.map,pwaxStat().mapWait]"); pg.wait_for_timeout(5000); m1 = J("[__M.map,__M.mapAt]")
    ok(m0[0] == 0 and m0[1] >= 1, 'no loudness map render in the first 1.5 s after Stop (asked at once, it waits)', m0)
    ok(m1[0] >= 1 and m1[1] >= 1900, 'the map is measured after the 2 s (first render %d ms after Stop)' % m1[1], m1)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
