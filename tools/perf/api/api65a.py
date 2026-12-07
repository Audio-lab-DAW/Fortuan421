#!/usr/bin/env python3
"""Task API-65 (speed, light engine note: masks and filters cost Layerize each repainting frame): which visible elements
have a CSS mask, filter, backdrop-filter, blend mode or clip-path while playing (pseudo-elements too), grouped by element.
Same setup as frame_budget.py (gate size, mixer and devices open, playing).  python3 tools/perf/api/api65a.py [--size gate]
Result v0.904: 136 masked grain <b> (lspG), ~100 clip-path light boxes (lspH, 16.8 Mpx); the rest is small."""
import sys, os, json, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
JS = r'''()=>{const vw=innerWidth,vh=innerHeight,g={};
 const name=e=>e.tagName.toLowerCase()+(e.className&&typeof e.className==='string'?'.'+e.className.trim().split(/\s+/).slice(0,2).join('.'):'')+(e.id?'#'+e.id:'');
 const chk=(e,cs,pse)=>{const f=[];
  if(cs.maskImage&&cs.maskImage!=='none'||cs.webkitMaskImage&&cs.webkitMaskImage!=='none')f.push('mask');
  if(cs.filter&&cs.filter!=='none')f.push('filter');
  if(cs.backdropFilter&&cs.backdropFilter!=='none')f.push('backdrop');
  if(cs.mixBlendMode&&cs.mixBlendMode!=='normal')f.push('blend:'+cs.mixBlendMode);
  if(cs.clipPath&&cs.clipPath!=='none')f.push('clip');
  if(!f.length)return;const r=e.getBoundingClientRect();if(!r.width||!r.height)return;
  const vis=!(r.bottom<0||r.top>vh||r.right<0||r.left>vw);
  const k=f.join('+')+'  '+name(e)+(pse||'')+'  < '+(e.parentElement?name(e.parentElement):'');
  const o=g[k]||(g[k]={n:0,vis:0,px:0});o.n++;if(vis){o.vis++;o.px+=r.width*r.height}};
 for(const e of document.querySelectorAll('body *')){chk(e,getComputedStyle(e));chk(e,getComputedStyle(e,'::before'),'::before');chk(e,getComputedStyle(e,'::after'),'::after')}
 return Object.entries(g).map(([k,v])=>({k,...v})).sort((a,b)=>b.vis-a.vis||b.n-a.n).slice(0,40)}'''

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--size', default='gate'); ap.add_argument('--glass', default='solid'); a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]
    src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], **({'executable_path': os.environ['AL_CHROME']} if os.environ.get('AL_CHROME') else {}))
        pg = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']).new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, settings=False, bars=16, beat=0, glass=a.glass))
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
        r = pg.evaluate(JS); b.close()
    print('  all  vis  Mpx(css)  what  element < parent')
    for t in r: print('%5d %4d %7.3f  %s' % (t['n'], t['vis'], t['px'] / 1e6, t['k']))
if __name__ == '__main__': main()
