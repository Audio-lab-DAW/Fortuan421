#!/usr/bin/env python3
"""Task API row 18 (one GPU renderer for meters), census: 2D canvas ops per canvas: same setup as frame_budget.py (gate size, mixer and devices open,
playing). Wraps drawImage for 4 s and prints, per calling function, calls a second, how many drew at a fractional
position or with scaling, and the destination pixels a second.
  python3 tools/perf/api/api31a.py [--size gate] [--glass solid]"""
import sys, os, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
INIT = r'''(()=>{const P=CanvasRenderingContext2D.prototype;window.__A18={on:false,m:{}};
 const key=c=>{if(!c)return'?';if(c.__k)return c.__k;let e=c,p=[];for(let i=0;i<3&&e&&e.tagName;i++,e=e.parentElement){p.push(e.tagName.toLowerCase()+(e.id?'#'+e.id:'')+(e.className&&typeof e.className=='string'?'.'+e.className.split(' ')[0]:''))}return c.__k=p.join('<')};
 for(const f of ['fillRect','strokeRect','clearRect','fill','stroke','fillText','drawImage','putImageData','beginPath','lineTo','arc','roundRect']){const o=P[f];if(!o)continue;P[f]=function(...a){const S=window.__A18;if(S.on){const t0=performance.now();const r=o.apply(this,a);const k=key(this.canvas);const m=S.m[k]||(S.m[k]={n:0,ms:0,w:this.canvas.width,h:this.canvas.height,ops:{}});m.n++;m.ms+=performance.now()-t0;m.ops[f]=(m.ops[f]||0)+1;return r}return o.apply(this,a)}}})()'''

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
        pg.evaluate('()=>{__A18.m={};__A18.on=true}'); pg.wait_for_timeout(4000); r = pg.evaluate('()=>{__A18.on=false;return __A18.m}'); b.close()
    tot=sum(v['n'] for v in r.values())
    print('total ops/s %.0f, canvases drawing %d'%(tot/4,len(r)))
    print('  ops/s  opms/s  size  canvas  top ops')
    for k, v in sorted(r.items(), key=lambda kv: -kv[1]['n'])[:30]:
        print('%8.0f %6.1f %5dx%-5d %s  %s' % (v['n']/4, v['ms']/4, v['w'], v['h'], k[:70], sorted(v['ops'].items(),key=lambda x:-x[1])[:4]))
if __name__ == '__main__': main()
