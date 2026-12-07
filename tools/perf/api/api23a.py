#!/usr/bin/env python3
"""Task API row 23 (virtual lists), part 1: where do the page's elements live? Same setup as frame_budget.py (gate size,
mixer and devices open, playing). Prints the total element count and the containers holding the most elements, with how
many of their children are outside the visible area (the rows a virtual list would not build).
  python3 tools/perf/api/api23a.py [--size gate]"""
import sys, os, json, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
JS = r'''()=>{const all=document.getElementsByTagName('*').length,vw=innerWidth,vh=innerHeight,out=[];
 const name=e=>e.tagName.toLowerCase()+(e.id?'#'+e.id:'')+(e.className&&typeof e.className==='string'?'.'+e.className.trim().split(/\s+/).slice(0,2).join('.'):'');
 for(const e of document.querySelectorAll('body *')){const k=e.children.length;if(k<12)continue;const n=e.getElementsByTagName('*').length;
  let off=0,hid=0;const pr=e.getBoundingClientRect();for(const c of e.children){const r=c.getBoundingClientRect();if(!r.width&&!r.height){hid++;continue}
   if(r.bottom<Math.max(0,pr.top)||r.top>Math.min(vh,pr.bottom)||r.right<Math.max(0,pr.left)||r.left>Math.min(vw,pr.right))off++}
  out.push({n,k,off,hid,name:name(e),par:e.parentElement?name(e.parentElement):''})}
 out.sort((a,b)=>b.n-a.n);return {all,top:out.slice(0,25)}}'''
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
    print('elements', r['all']); print('  all  kids  off  hidden  container < parent')
    for t in r['top']: print('%6d %5d %4d %6d  %s < %s' % (t['n'], t['k'], t['off'], t['hid'], t['name'], t['par']))
if __name__ == '__main__': main()
