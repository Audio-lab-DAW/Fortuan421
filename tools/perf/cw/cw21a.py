#!/usr/bin/env python3
"""Task CW, docs/perf/later.md row 21 (a number-text cache for read-outs): how much text drawing (fillText, strokeText, measureText) costs
on the page thread while playing, same setup as frame_budget.py (gate size, mixer and devices open, playing), per canvas, for 4 s.
Row 21's rule: build a digit atlas only if read-out text costs over ~0.5 ms a frame.
  python3 tools/perf/cw/cw21a.py [--size gate] [--glass solid]"""
import sys, os, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
INIT = r'''(()=>{const P=CanvasRenderingContext2D.prototype;window.__A18={on:false,m:{},fr:0};
 const key=c=>{if(!c)return'?';if(c.__k)return c.__k;let e=c,p=[];for(let i=0;i<3&&e&&e.tagName;i++,e=e.parentElement){p.push(e.tagName.toLowerCase()+(e.id?'#'+e.id:'')+(e.className&&typeof e.className=='string'?'.'+e.className.split(' ')[0]:''))}return c.__k=p.join('<')};
 for(const f of ['fillText','strokeText','measureText']){const o=P[f];if(!o)continue;P[f]=function(...a){const S=window.__A18;if(S.on){const t0=performance.now();const r=o.apply(this,a);const k=key(this.canvas);const m=S.m[k]||(S.m[k]={n:0,ms:0,w:this.canvas.width,h:this.canvas.height,ops:{}});m.n++;m.ms+=performance.now()-t0;m.ops[f]=(m.ops[f]||0)+1;return r}return o.apply(this,a)}}})()'''

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--size', default='gate'); ap.add_argument('--glass', default='solid'); a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]
    src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], **({'executable_path': os.environ['AL_CHROME']} if os.environ.get('AL_CHROME') else {}))
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); cx.add_init_script(INIT); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, settings=False, bars=16, beat=0, glass=a.glass))
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
        pg.evaluate('()=>{__A18.m={};__A18.fr=0;__A18.on=true;const f=()=>{if(__A18.on){__A18.fr++;requestAnimationFrame(f)}};requestAnimationFrame(f)}'); pg.wait_for_timeout(4000); r = pg.evaluate('()=>{__A18.on=false;return __A18.m}'); fr = pg.evaluate('()=>__A18.fr'); b.close()
    tot=sum(v['n'] for v in r.values()); ms=sum(v['ms'] for v in r.values()); fr=max(1,fr)
    print('%d frames in 4 s (%.0f fps); text calls %.0f a second on %d canvases; %.3f ms a frame, %.1f ms a second' % (fr, fr/4, tot/4, len(r), ms/fr, ms/4))
    print('  calls/s  ms/s  size  canvas  ops')
    for k, v in sorted(r.items(), key=lambda kv: -kv[1]['ms'])[:15]:
        print('%8.0f %6.2f %5dx%-5d %s  %s' % (v['n']/4, v['ms']/4, v['w'], v['h'], k[:70], sorted(v['ops'].items(),key=lambda x:-x[1])))
    ro=sum(v['ms'] for k,v in r.items() if not k.startswith('canvas#arr'))
    print('read-outs (every canvas but the arrangement #arr, whose text is clip names and bar numbers): %.3f ms a frame, %.1f ms a second' % (ro/fr, ro/4))
    print('row 21 rule (build if read-out text > 0.5 ms a frame):', 'BUILD' if ro/fr > 0.5 else 'below, not built')
if __name__ == '__main__': main()
