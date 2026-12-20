#!/usr/bin/env python3
"""Task PWA: what the page's own audio does while 421Thalamus (a stand-in) plays. Fractals, Playing buffer on (render ahead forced).
   Counts over SECS of play: offline renders started (by length), seconds the real AudioContext ran, syncGraph calls, wakes.
   python3 tools/perf/pwa/pwa_measure.py [index.html] [secs] [pwaX: 1|0]"""
import sys, os, json
H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(H, '..', '..', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
SECS = float(sys.argv[2]) if len(sys.argv) > 2 else 20
X = (sys.argv[3] if len(sys.argv) > 3 else '1') != '0'
SRC = open(F, encoding='utf-8').read()
CHROME = '/usr/bin/google-chrome' if os.path.exists('/usr/bin/google-chrome') else None
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve(c==='caps'?{ok:true,devGr:true,devDuck:true,click:true,eqSpec:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
INIT = "if(!sessionStorage.getItem('c1i')){sessionStorage.setItem('c1i','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
def measure(src=SRC, secs=SECS, x=X, native=True, quiet=False):
    with sync_playwright() as p:
        b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"], **({'executable_path': CHROME} if CHROME else {}))
        pg = b.new_context(viewport={'width': 1600, 'height': 1000}).new_page(); logs = []
        pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=src) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
        pg.add_init_script(INIT)
        pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=180000); pg.wait_for_timeout(3500)
        pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
        R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
        J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
        R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
        R("UI.pwaX=" + ('true' if x else 'false'))
        if native: R(STUB)
        # the Playing buffer (Latency: lowest): render ahead then runs by itself (LT2.forced), as on the bench Mac
        R("UI.lat4=1;UI.ltPlayBuf=128;UI.ltRa=false;UI.countIn=false;S.click=false;S.loop=true;ensureCtx();ctx.resume();const t=S.tracks.find(t=>t.kind==='inst');if(t)selT=t.id;restartAudio(true);LT.cur='play'")
        pg.wait_for_timeout(1500)
        # counters: offline renders (the page's own OfflineAudioContext class), syncGraph calls, real context running time (sampled)
        R("""window.__M={off:0,offSec:0,sg:0,run:0,n:0,who:{}};
          {const P=OfflineAudioContext.prototype,f=P.startRendering;P.startRendering=function(){__M.off++;__M.offSec+=this.length/this.sampleRate;try{const w=(new Error().stack.match(/at (?:async )?(\\w+)/g)||[]).slice(1,4).join(' < ').replace(/at (async )?/g,'');__M.who[w]=(__M.who[w]||0)+1}catch(e){}return f.apply(this,arguments)}}
          {const _g=syncGraph;syncGraph=function(){__M.sg++;return _g.apply(this,arguments)}}
          setInterval(()=>{__M.n++;if(ctx&&%s==='running')__M.run++},100)""" % REAL)
        if native: R("NBE.on=NBE.ready=true;PWR.needKey=''")
        R("LT.cur='play';pos=0;PWP.g=performance.now();start()")
        pg.wait_for_timeout(1000)
        st = J("({cur:LT.cur,on:LTRA.on,forced:LT2.forced,lp:!!LTRA.lp,pwOn:pwOn()})")
        pg.wait_for_timeout(int(secs * 1000))
        m = J("__M"); w = J("({wakes:PWZ.wakes,rest:PWZ.on,why:pwcWhy(),win:LTRA.st.win,tracks:LTRA.T.size,play:play.on,stat:(typeof pwaxStat==='function'?pwaxStat():null)})")
        # Stop: when does the loudness map start to render?
        R("__M.off=0;__M.who={};try{S.tracks[1].vol=(S.tracks[1].vol||.8)*.97;changed(true)}catch(e){}"); pg.wait_for_timeout(300)
        R("__M.t0=performance.now();__M.first=0;{const P=OfflineAudioContext.prototype,f=P.startRendering;P.startRendering=function(){if(!__M.first)__M.first=performance.now()-__M.t0;return f.apply(this,arguments)}};stop()")
        pg.wait_for_timeout(6000); s = J("({first:__M.first,off:__M.off,who:__M.who})")
        b.close()
    r = dict(state=st, renders=m['off'], renderAudioSec=round(m['offSec'], 1), who=m['who'], syncGraph=m['sg'], ctxRunningPct=round(100 * m['run'] / max(1, m['n'])), after=w, stop=s, errors=logs[:3])
    if not quiet: print(json.dumps(r, indent=1))
    return r
if __name__ == '__main__': measure()
