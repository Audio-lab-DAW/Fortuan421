#!/usr/bin/env python3
"""Task PX (performance lead): who asks for animation frames, and who runs timers? The census for the frame scheduler (PX1).
Same setup as frame_budget.py (Fractals, mixer and devices open). Counts every requestAnimationFrame callback and every
setInterval/setTimeout callback by name (or by the start of its source), with calls a second and ms a second.

  python3 tools/perf/raf_census.py                 idle (after playing 3 s and stopping), 4k, 5 s
  python3 tools/perf/raf_census.py --play          while playing
  python3 tools/perf/raf_census.py --index other.html --size gate --secs 8 --json out.json

Read it right: the cloud draws about 10 frames a second, so 'a second' numbers of per-frame loops are small here; look at
calls a FRAME (the first column of the frame table): a loop with 1.00 runs every frame, idle or not."""
import sys, os, json, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, HERE)
JS = r"""()=>{const W=window,C=W.__pxc={raf:{},tm:{},frames:0,t0:performance.now(),lt:-1};
 const key=f=>(f.name||'')+' | '+String(f).replace(/\s+/g,' ').slice(0,90);
 const wrap=(f,B,k)=>function(){const a=performance.now();try{return f.apply(this,arguments)}finally{const r=B[k]||(B[k]={n:0,ms:0});r.n++;r.ms+=performance.now()-a}};
 const raf=W.requestAnimationFrame;W.requestAnimationFrame=function(f){if(typeof f!=='function')return raf(f);const g=wrap(f,C.raf,key(f));return raf(function(t){if(t!==C.lt){C.lt=t;C.frames++}return g(t)})};
 const si=W.setInterval;W.setInterval=function(f,ms,...a){return typeof f==='function'?si(wrap(f,C.tm,'every '+ms+' ms '+key(f)),ms,...a):si(f,ms,...a)};
 const st=W.setTimeout;W.setTimeout=function(f,ms,...a){return typeof f==='function'?st(wrap(f,C.tm,'after '+(ms|0)+' ms '+key(f)),ms,...a):st(f,ms,...a)}}"""

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--index', default=os.path.join(ROOT, 'index.html')); ap.add_argument('--size', default='4k')
    ap.add_argument('--secs', type=float, default=5); ap.add_argument('--play', action='store_true'); ap.add_argument('--glass', default='solid'); ap.add_argument('--json'); ap.add_argument('--cpu', type=int, default=0, help='also a CPU profile: the N functions with the most time')
    a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]; src = open(a.index, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        try:
            cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
            pg = cx.new_page(); pg.on('pageerror', lambda e: print('page error:', str(e)[:300]))
            pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
            pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
            pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(HERE, 'px_measure.js'), encoding='utf-8').read())
            pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=0, glass=a.glass))
            pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
            if not a.play: pg.evaluate('__PX.stop()'); pg.wait_for_timeout(6000)
            # timers set before this moment keep running unseen (repeating timers); the wrapper sees everything asked for from now on
            pg.evaluate(JS); pg.wait_for_timeout(600); pg.evaluate('()=>{const C=__pxc;C.raf={};C.tm={};C.frames=0;C.t0=performance.now()}')
            cdp = None
            if a.cpu:
                cdp = cx.new_cdp_session(pg); cdp.send('Profiler.enable'); cdp.send('Profiler.setSamplingInterval', {'interval': 250}); cdp.send('Profiler.start')
            pg.wait_for_timeout(int(a.secs * 1000))
            prof = cdp.send('Profiler.stop')['profile'] if cdp else None
            r = pg.evaluate('()=>({raf:__pxc.raf,tm:__pxc.tm,frames:__pxc.frames,secs:(performance.now()-__pxc.t0)/1000,v:AudioLab.version})')
        finally:
            b.close()
    fr = max(1, r['frames']); sec = r['secs']
    print('v%s, %s, %s: %d frames in %.1f s (%.1f a second)' % (r['v'], a.size, 'playing' if a.play else 'idle', r['frames'], sec, fr / sec))
    print('animation frame callbacks: calls a frame, ms a frame, ms a second, who')
    tot = 0
    for k, v in sorted(r['raf'].items(), key=lambda x: -x[1]['ms']):
        tot += v['ms']; print('  %5.2f %7.3f %7.1f  %s' % (v['n'] / fr, v['ms'] / fr, v['ms'] / sec, k[:120]))
    print('  all: %.2f ms a frame, %.1f ms a second, %d loops' % (tot / fr, tot / sec, len(r['raf'])))
    print('timers set in the window (one-shot and newly set repeating ones): calls a second, ms a second, who')
    for k, v in sorted(r['tm'].items(), key=lambda x: -x[1]['ms'])[:25]:
        print('  %6.1f %7.1f  %s' % (v['n'] / sec, v['ms'] / sec, k[:130]))
    if prof:
        N = {n['id']: n for n in prof['nodes']}; par = {}
        for n in prof['nodes']:
            for c in n.get('children', []): par[c] = n['id']
        dts = prof.get('timeDeltas', []); self_ = {}; incl = {}
        nm = lambda n: '%s:%d' % (n['callFrame']['functionName'] or '?', n['callFrame']['lineNumber'] + 1)
        for i, sid in enumerate(prof['samples']):
            dt = dts[i] / 1000 if i < len(dts) else 0; k = nm(N[sid]); self_[k] = self_.get(k, 0) + dt; seen = set(); x = sid
            while x is not None:
                k = nm(N[x])
                if k not in seen: seen.add(k); incl[k] = incl.get(k, 0) + dt
                x = par.get(x)
        print('CPU profile (function:line of index.html): ms a second, own time')
        for k, v in sorted(self_.items(), key=lambda x: -x[1])[:a.cpu]: print('  %7.1f  %s' % (v / sec, k))
        print('CPU profile: ms a second, with everything the function calls')
        for k, v in sorted(incl.items(), key=lambda x: -x[1])[:a.cpu * 2]: print('  %7.1f  %s' % (v / sec, k))
    if a.json: json.dump(r, open(a.json, 'w'), indent=1)

if __name__ == '__main__': main()
