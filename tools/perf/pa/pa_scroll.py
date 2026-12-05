#!/usr/bin/env python3
"""Task PA (scroll variant pa_scroll.py: follow off, scroll tiles on as on the Mac, synthetic trackpad scroll and zoom over the
arrangement while playing).  Task PA: where the arrangement's full draw spends its time. A CPU profile while playing (raf_census.py's setup),
own time of every function called under the given root (default: lane A's drawArr, the first one in index.html), ms a frame,
with the hottest lines (positionTicks).  python3 tools/perf/pa/pa_prof.py [--index f] [--size 4k] [--root drawArr] [--secs 6]"""
import sys, os, argparse, re
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--index', default=os.path.join(ROOT, 'index.html')); ap.add_argument('--size', default='4k')
    ap.add_argument('--secs', type=float, default=6); ap.add_argument('--root', default='drawArr'); ap.add_argument('--rootline', type=int, default=0); ap.add_argument('--n', type=int, default=30); ap.add_argument('--mode', default='scroll'); ap.add_argument('--tiles', type=int, default=1)
    a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]; src = open(a.index, encoding='utf-8').read(); L = src.split('\n')
    rl = a.rootline or next(i + 1 for i, l in enumerate(L) if l.startswith('function ' + a.root + '('))
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf'])
        pg = cx.new_page(); pg.on('pageerror', lambda e: print('page error:', str(e)[:300]))
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=0, glass='solid'))
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(1500)
        pg.evaluate('o=>AudioLab.run(`UI.follow=false;${o.t?"UVT.on=true;":""}const r=arr.getBoundingClientRect(),cx=r.left+r.width*.6,cy=r.top+r.height*.4;let k=0;window.__paI=setInterval(()=>{k++;const z=${o.z?1:0}&&(k>>5)%2;arr.dispatchEvent(new WheelEvent("wheel",{deltaX:z?0:(k>>6)%2?-6:6,deltaY:z?((k>>6)%2?-2:2):0,ctrlKey:!!z,clientX:cx,clientY:cy,bubbles:true,cancelable:true,deltaMode:0}))},8)`)', dict(t=a.tiles, z=a.mode=='zoom')); pg.wait_for_timeout(1500)
        pg.evaluate('()=>{window.__paF=0;(function f(){__paF++;requestAnimationFrame(f)})()}')
        cdp = cx.new_cdp_session(pg); cdp.send('Profiler.enable'); cdp.send('Profiler.setSamplingInterval', {'interval': 200}); cdp.send('Profiler.start')
        f0 = pg.evaluate('__paF'); pg.wait_for_timeout(int(a.secs * 1000)); f1 = pg.evaluate('__paF')
        prof = cdp.send('Profiler.stop')['profile']; b.close()
    fr = max(1, f1 - f0)
    N = {n['id']: n for n in prof['nodes']}; par = {}
    for n in prof['nodes']:
        for c in n.get('children', []): par[c] = n['id']
    def under(x):
        while x is not None:
            cf = N[x]['callFrame']
            if cf['functionName'] == a.root and cf['lineNumber'] + 1 == rl: return True
            x = par.get(x)
        return False
    dts = prof['timeDeltas']; own = {}; tot = 0; ids = {}; kid = {}
    def child(x):  # the direct callee of the root on this sample's stack, with the root's calling line
        prev = None
        while x is not None:
            cf = N[x]['callFrame']
            if cf['functionName'] == a.root and cf['lineNumber'] + 1 == rl: return prev
            prev = x; x = par.get(x)
    for i, sid in enumerate(prof['samples']):
        if not under(sid): continue
        dt = dts[i] / 1000; n = N[sid]; k = '%s:%d' % (n['callFrame']['functionName'] or '?', n['callFrame']['lineNumber'] + 1)
        own[k] = own.get(k, 0) + dt; tot += dt; ids.setdefault(k, set()).add(sid)
        c = child(sid); ck = 'own' if c is None else '%s:%d' % (N[c]['callFrame']['functionName'] or '?', N[c]['callFrame']['lineNumber'] + 1); kid[ck] = kid.get(ck, 0) + dt
    print('%d frames; under %s:%d %.2f ms a frame' % (fr, a.root, rl, tot / fr))
    for k, v in sorted(own.items(), key=lambda x: -x[1])[:a.n]:
        lines = {}
        for sid in ids[k]:
            for t in N[sid].get('positionTicks', []): lines[t['line']] = lines.get(t['line'], 0) + t['ticks']
        top = sorted(lines.items(), key=lambda x: -x[1])[:3]
        print('  %6.3f  %-34s %s' % (v / fr, k, ' '.join('L%d:%d' % t for t in top)))
    print('by direct callee of the root (with everything it calls):')
    for k, v in sorted(kid.items(), key=lambda x: -x[1])[:a.n]: print('  %6.3f  %s' % (v / fr, k))
if __name__ == '__main__': main()
