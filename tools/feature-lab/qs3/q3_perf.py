#!/usr/bin/env python3
"""task QS3 Q3: what Quasar's display adds to a frame. The frame budget's setup (tools/perf/px_measure.js: Fractals, mixer and
devices open, full look) at 2194x1139 at 1.75x, a Quasar track added and its panel shown, playing, with a stand-in engine and a
stand-in report fed 23 times a second (as 421Thalamus sends it: every 2048 frames at 48 kHz). Times the display's own work per
frame (the drawIV hook: the check, and the paint when a report came in) and per paint, then idle (no reports).
   python3 tools/feature-lab/qs3/q3_perf.py [index.html] [secs]"""
import sys, os, json
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html'); SECS = float(sys.argv[2]) if len(sys.argv) > 2 else 6
SRC = open(F, encoding='utf-8').read()
STUB = """const QSAPI={live(){},cmd(){return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},on(f){return()=>{}},project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=QSAPI;"""
WRAP = """window.__Q={ms:0,n:0,frames:0};{const _t=qsvTick;qsvTick=function(){const t0=performance.now();_t();__Q.ms+=performance.now()-t0;__Q.n++}}
  (function f(){__Q.frames++;requestAnimationFrame(f)})();"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"])
    c = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); pg = c.new_page()
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script("localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda s: pg.evaluate('c=>AudioLab.run(c)', s)
    R(open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
    pg.evaluate('o=>__PX.setup(o)', dict(zoom=1, full=True, mixer=True, devices=True, settings=False, bars=16, beat=16, glass=None)); pg.wait_for_timeout(1500)
    R("runCommand('inst.quasar.add');const I=S.tracks[S.tracks.length-1].inst;I.dsk=-12;I.dspots=4;I.drn=-18;renderFx()"); R(STUB + "NBE.on=true;NBE.ready=true"); R(WRAP)
    pg.wait_for_timeout(800)
    out = {}
    for phase in ('playing', 'idle'):
        if phase == 'playing':
            pg.evaluate('b=>__PX.play(b)', 16)
            R("window.__QI=setInterval(()=>{const t=S.tracks.find(x=>qsOK(x.inst)),k=performance.now()/1000;nbMIn({di:{[String(t.id)]:[1,2,.3,(k*1.3)%1,Math.max(0,1-(k%3)/2),(k%3)>2?.4:0,(k*.1)%1,0,0,(k*.9)%1,(k*.6)%1,(k*.45)%1,(k*.36)%1,0,0]}})},43)")
        else:
            R("clearInterval(window.__QI)"); pg.evaluate('__PX.stop()'); pg.wait_for_timeout(1500)
        pg.wait_for_timeout(500); s0 = json.loads(R("JSON.stringify([__Q,QS_HOOKS.stat()])"))
        pg.wait_for_timeout(int(SECS * 1000)); s1 = json.loads(R("JSON.stringify([__Q,QS_HOOKS.stat()])"))
        fr = max(1, s1[0]['frames'] - s0[0]['frames']); ms = s1[0]['ms'] - s0[0]['ms']; pa = s1[1]['paints'] - s0[1]['paints']
        out[phase] = dict(frames=fr, ticks=s1[0]['n'] - s0[0]['n'], paints=pa, ms_per_frame=round(ms / fr, 4), ms_per_paint=round(ms / max(1, pa), 3), fed=s1[1]['fed'] - s0[1]['fed'])
    print(json.dumps(out, indent=1)); b.close()
