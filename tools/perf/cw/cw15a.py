#!/usr/bin/env python3
"""Task CW, docs/perf/later.md row 15 (glass engine): which WebGL calls take the page thread's time while playing, per glass canvas,
same setup as frame_budget.py (gate size, mixer and devices open, playing), for 4 s; plus each engine's own stats over the same time.
  python3 tools/perf/cw/cw15a.py [--size gate] [--glass glass] [index.html]"""
import sys, os, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
INIT = r'''(()=>{const P=WebGL2RenderingContext.prototype;window.__C15={on:false,m:{},fr:0};
 const key=c=>{if(!c)return'?';if(c.__k)return c.__k;let e=c,p=[];for(let i=0;i<2&&e&&e.tagName;i++,e=e.parentElement){p.push(e.tagName.toLowerCase()+(e.id?'#'+e.id:'')+(e.className&&typeof e.className=='string'?'.'+e.className.split(' ')[0]:''))}return c.__k=p.join('<')};
 for(const f of Object.getOwnPropertyNames(P)){let d;try{d=Object.getOwnPropertyDescriptor(P,f)}catch(e){continue}if(!d||typeof d.value!=='function')continue;const o=d.value;
  P[f]=function(...a){const S=window.__C15;if(!S.on)return o.apply(this,a);const t0=performance.now();const r=o.apply(this,a);const dt=performance.now()-t0;const k=key(this.canvas);const m=S.m[k]||(S.m[k]={ms:0,w:this.canvas.width,h:this.canvas.height,ops:{}});m.ms+=dt;const q=m.ops[f]||(m.ops[f]=[0,0]);q[0]++;q[1]+=dt;return r}}})()'''
ST = r'''(()=>{const o={};const add=(n,g)=>{if(g&&g.stats)o[n]=Object.assign({},g.stats)};add('GLE',GLE.g);(GLF.L||[]).forEach((L,i)=>add('GLF'+i,L&&L.g));add('DVG',DVG.g);return JSON.stringify(o)})()'''
def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--size', default='gate'); ap.add_argument('--glass', default='glass'); ap.add_argument('index', nargs='?', default=os.path.join(ROOT, 'index.html')); a = ap.parse_args()
    import json
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]
    src = open(a.index, encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], **({'executable_path': os.environ['AL_CHROME']} if os.environ.get('AL_CHROME') else {}))
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); cx.add_init_script(INIT); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=True, devices=True, settings=False, bars=16, beat=0, glass=a.glass))
        pg.evaluate('b=>__PX.play(b)', 0); pg.wait_for_timeout(3000)
        s0 = json.loads(pg.evaluate('c=>AudioLab.run(c)', ST) or '{}')
        pg.evaluate('()=>{__C15.m={};__C15.fr=0;__C15.on=true;const f=()=>{if(__C15.on){__C15.fr++;requestAnimationFrame(f)}};requestAnimationFrame(f)}'); pg.wait_for_timeout(4000)
        r = pg.evaluate('()=>{__C15.on=false;return __C15.m}'); fr = pg.evaluate('()=>__C15.fr')
        s1 = json.loads(pg.evaluate('c=>AudioLab.run(c)', ST) or '{}'); b.close()
    fr = max(1, fr); ms = sum(v['ms'] for v in r.values())
    print('%d frames in 4 s (%.1f fps); WebGL calls on the page thread: %.2f ms a frame, %.0f ms a second' % (fr, fr/4, ms/fr, ms/4))
    for k, v in sorted(r.items(), key=lambda kv: -kv[1]['ms']):
        top = sorted(v['ops'].items(), key=lambda x: -x[1][1])[:6]
        print('  %7.1f ms/s  %5dx%-5d %s' % (v['ms']/4, v['w'], v['h'], k[:60]))
        print('        ' + ' · '.join('%s %d/s %.1f ms/s' % (f, n/4, t/4) for f, (n, t) in top))
    print('engine stats over the 4 s (per second):')
    for n in s1:
        d = {k: (s1[n][k]-s0.get(n, {}).get(k, 0))/4 for k in s1[n] if isinstance(s1[n][k], (int, float))}
        print('  %-5s ' % n + ' · '.join('%s %.1f' % (k, v) for k, v in d.items() if v))
if __name__ == '__main__': main()
