#!/usr/bin/env python3
"""Task PA 10: in-page time of the outermost drawArr while scrolling with follow off and the scroll tiles on (pa_scroll's setup),
split by the tiles' mode (shift / edit / full), A/B interleaved.  python3 tools/perf/pa/pa10_ab.py old.html new.html [--size 4k] [--rounds 3] [--secs 6]
PA_CLIPS=1 adds 16 short clips to every track (a dense song)."""
import sys, os, argparse, statistics
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
def run(path, s, secs):
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    src = open(path, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, bars=16, beat=0, glass='solid'))
        if os.environ.get('PA_CLIPS'): pg.evaluate("()=>AudioLab.run(`S.tracks.forEach(t=>{if(t.kind==='group'||t.kind==='return')return;const c0=t.clips.find(c=>c.notes);if(!c0)return;for(let k=0;k<16;k++){const c=JSON.parse(JSON.stringify(c0));c.id='pa10_'+t.id+'_'+k;c.start=4+k*4;c.len=2;c.off=0;t.clips.push(c)}});V.x=8;dirty=true`)")  # PA_CLIPS=1: a dense song (16 short clips a track)
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(1500)
        pg.evaluate('()=>AudioLab.run(`UI.follow=false;UVT.on=true;const r=arr.getBoundingClientRect(),cx=r.left+r.width*.6,cy=r.top+r.height*.4;let k=0;window.__paI=setInterval(()=>{k++;arr.dispatchEvent(new WheelEvent("wheel",{deltaX:(k>>6)%2?-6:6,deltaY:0,clientX:cx,clientY:cy,bubbles:true,cancelable:true,deltaMode:0}))},8);'
                    'window.__paT=[];const _d=drawArr;drawArr=function(p){if(p)return _d.apply(this,arguments);const t0=performance.now();const r=_d.apply(this,arguments);__paT.push([performance.now()-t0,UVT.last.mode]);return r}`)')
        pg.wait_for_timeout(int(secs * 1000)); T = pg.evaluate('()=>window.__paT')
        b.close()
    return T
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('a'); ap.add_argument('b'); ap.add_argument('--size', default='4k'); ap.add_argument('--rounds', type=int, default=3); ap.add_argument('--secs', type=float, default=6)
    a = ap.parse_args()
    from frame_budget import SIZES
    s = SIZES[a.size]; res = {a.a: [], a.b: []}
    for _ in range(a.rounds):
        for p in (a.a, a.b): res[p] += run(p, s, a.secs) or []
    for p, T in res.items():
        print(os.path.basename(p))
        for m in ('shift', 'edit', 'full'):
            v = [t for t, k in T if k == m]
            if v: print('  %-5s n=%4d median %.3f mean %.3f ms' % (m, len(v), statistics.median(v), statistics.mean(v)))
if __name__ == '__main__': main()
