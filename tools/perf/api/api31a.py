#!/usr/bin/env python3
"""Task API row 31 (integer-pixel drawImage), census: same setup as frame_budget.py (gate size, mixer and devices open,
playing). Wraps drawImage for 4 s and prints, per calling function, calls a second, how many drew at a fractional
position or with scaling, and the destination pixels a second.
  python3 tools/perf/api/api31a.py [--size gate] [--glass solid]"""
import sys, os, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
INIT = r'''(()=>{const P=CanvasRenderingContext2D.prototype,o=P.drawImage;window.__API31={on:false,m:{}};
 P.drawImage=function(im,...a){const S=window.__API31;if(S.on){let k='?';try{const l=(new Error().stack||'').split('\n')[2]||'';const mm=l.match(/at (?:Object\.|HTMLCanvasElement\.)?([\w$.]+)/);k=mm?mm[1]:l.trim().slice(0,40)}catch(e){}
  const iw=im.width||0,ih=im.height||0;let dx,dy,dw,dh,sw,sh;if(a.length===2){[dx,dy]=a;dw=sw=iw;dh=sh=ih}else if(a.length===4){[dx,dy,dw,dh]=a;sw=iw;sh=ih}else{sw=a[2];sh=a[3];dx=a[4];dy=a[5];dw=a[6];dh=a[7]}
  const t=this.getTransform(),fx=dx*t.a+t.e,fy=dy*t.d+t.f,frac=Math.abs(fx-Math.round(fx))>.01||Math.abs(fy-Math.round(fy))>.01,
   sc=Math.abs(dw*t.a-sw)>.5||Math.abs(dh*t.d-sh)>.5||t.b||t.c;const r=S.m[k]||(S.m[k]={n:0,fr:0,sc:0,px:0});r.n++;if(frac)r.fr++;if(sc)r.sc++;r.px+=Math.abs(dw*dh*t.a*t.d)}
  return o.call(this,im,...a)}})()'''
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
        pg.evaluate('()=>{__API31.m={};__API31.on=true}'); pg.wait_for_timeout(4000); r = pg.evaluate('()=>{__API31.on=false;return __API31.m}'); b.close()
    print('  calls/s  frac  scaled   Mpx/s  caller')
    for k, v in sorted(r.items(), key=lambda kv: -kv[1]['px'])[:25]:
        print('%9.1f %5d %7d %7.2f  %s' % (v['n'] / 4, v['fr'], v['sc'], v['px'] / 4e6, k))
if __name__ == '__main__': main()
