#!/usr/bin/env python3
"""Task PW: what the main thread still does for audio while 421Thalamus plays. Like tools/perf/raf_census.py (task PX), but the
timer wrapper is installed before the page starts (repeating timers set at start-up are seen too), a stand-in 421Thalamus is on
(NBE.on, the same stub as tools/ui-tests/taskPW_5.py) and the song plays. Prints timers and frame loops by name, a CPU profile,
and the web engine's state (context, live worklet processors).
  python3 tools/perf/pw/pw_census.py [--index other.html] [--off] [--secs 6] [--cpu 25] [--json out.json]"""
import sys, os, json, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
JS = r"""(()=>{const W=window,C=W.__pxc={raf:{},tm:{},frames:0,t0:performance.now(),lt:-1};
 const key=f=>(f.name||'')+' | '+String(f).replace(/\s+/g,' ').slice(0,80);
 const wrap=(f,B,k)=>function(){const a=performance.now();try{return f.apply(this,arguments)}finally{const r=B[k]||(B[k]={n:0,ms:0});r.n++;r.ms+=performance.now()-a}};
 const raf=W.requestAnimationFrame.bind(W);W.requestAnimationFrame=function(f){if(typeof f!=='function')return raf(f);const g=wrap(f,C.raf,key(f));return raf(function(t){if(t!==C.lt){C.lt=t;C.frames++}return g(t)})};
 const si=W.setInterval.bind(W);W.setInterval=function(f,ms,...a){return typeof f==='function'?si(wrap(f,C.tm,'every '+ms+' ms '+key(f)),ms,...a):si(f,ms,...a)};
 const st=W.setTimeout.bind(W);W.setTimeout=function(f,ms,...a){return typeof f==='function'?st(wrap(f,C.tm,'after '+(ms|0)+' ms '+key(f)),ms,...a):st(f,ms,...a)}})()"""
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},
 cmd(c,o){return Promise.resolve(c==='caps'?{ok:true,devGr:true,devDuck:true,click:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
STATE = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<2000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return{live:ids.size,rest:typeof PWZ!=='undefined'&&PWZ.on,ctx:" + REAL + ",why:typeof pwcWhy==='function'?pwcWhy():''}})()"

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--index', default=os.path.join(ROOT, 'index.html')); ap.add_argument('--secs', type=float, default=6)
    ap.add_argument('--off', action='store_true', help='421Thalamus off (the web engine plays)'); ap.add_argument('--cpu', type=int, default=25); ap.add_argument('--json'); ap.add_argument('--devices', action='store_true', help='keep the devices panel shown')
    a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    src = open(a.index, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        try:
            cx = b.new_context(viewport={'width': 1600, 'height': 1000}); cx.add_init_script(JS)
            pg = cx.new_page(); pg.on('pageerror', lambda e: print('page error:', str(e)[:300]))
            pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
            pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(5000)
            R = lambda c: pg.evaluate('c=>AudioLab.run(c)', c)
            for m in pg.query_selector_all('.modal'): pass
            R("for(const m of document.querySelectorAll('.modal,#ws,#wsStart'))m.hidden=true")
            R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
            R(STUB); R("ensureCtx();ctx.resume()")
            if not a.devices: R("document.getElementById('fx').style.display='none';PWZ.visAt=-1e9")
            R("stop();NBE.on=NBE.ready=%s;PWR.needKey='';S.click=false;pos=8*4;start()" % ('false' if a.off else 'true')); pg.wait_for_timeout(5000)
            R("LTP.snd.length=0"); pg.evaluate('()=>{const C=__pxc;C.raf={};C.tm={};C.frames=0;C.t0=performance.now()}')
            cdp = cx.new_cdp_session(pg); cdp.send('Profiler.enable'); cdp.send('Profiler.setSamplingInterval', {'interval': 250}); cdp.send('Profiler.start')
            pg.wait_for_timeout(int(a.secs * 1000))
            prof = cdp.send('Profiler.stop')['profile']
            r = pg.evaluate('()=>({raf:__pxc.raf,tm:__pxc.tm,frames:__pxc.frames,secs:(performance.now()-__pxc.t0)/1000,v:AudioLab.version})')
            r['state'] = R(STATE)
        finally:
            b.close()
    fr = max(1, r['frames']); sec = r['secs']
    print('v%s, %s: %d frames in %.1f s; web engine %s' % (r['v'], '421Thalamus off' if a.off else '421Thalamus on (stand-in)', r['frames'], sec, json.dumps(r['state'])))
    print('timers: calls a second, ms a second, who'); tt = 0
    for k, v in sorted(r['tm'].items(), key=lambda x: -x[1]['ms']):
        tt += v['ms']
    for k, v in sorted(r['tm'].items(), key=lambda x: -x[1]['ms'])[:30]: print('  %6.1f %7.2f  %s' % (v['n'] / sec, v['ms'] / sec, k[:140]))
    print('  all timers: %.1f ms a second, %.0f calls a second' % (tt / sec, sum(v['n'] for v in r['tm'].values()) / sec))
    print('frame loops: calls a frame, ms a second, who'); rt = 0
    for k, v in sorted(r['raf'].items(), key=lambda x: -x[1]['ms'])[:12]: rt += v['ms']; print('  %5.2f %7.2f  %s' % (v['n'] / fr, v['ms'] / sec, k[:120]))
    N = {n['id']: n for n in prof['nodes']}; par = {}
    for n in prof['nodes']:
        for c in n.get('children', []): par[c] = n['id']
    dts = prof.get('timeDeltas', []); incl = {}
    nm = lambda n: '%s:%d' % (n['callFrame']['functionName'] or '?', n['callFrame']['lineNumber'] + 1)
    for i, sid in enumerate(prof['samples']):
        dt = dts[i] / 1000 if i < len(dts) else 0; seen = set(); x = sid
        while x is not None:
            k = nm(N[x])
            if k not in seen: seen.add(k); incl[k] = incl.get(k, 0) + dt
            x = par.get(x)
    print('CPU profile: ms a second, with callees')
    for k, v in sorted(incl.items(), key=lambda x: -x[1])[:a.cpu]: print('  %7.1f  %s' % (v / sec, k))
    r['incl'] = {k: v / sec for k, v in incl.items()}
    if a.json: json.dump(r, open(a.json, 'w'), indent=1)

if __name__ == '__main__': main()
