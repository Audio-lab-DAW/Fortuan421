#!/usr/bin/env python3
"""Task CW, docs/perf/later.md row 20 (picture atlas for knobs), the api20a probe the row asks for: how much the only canvas knob
family (lane AS's asKnob, Proxima Centauri's cockpit) costs while a knob is dragged. Gate size, solid glass, devices panel open on
a selected Proxima Centauri track, cockpit view. For 4 s a knob's value changes every frame (as a drag does); asKnob, asCtl (the
cockpit's dirty-rectangle redraw) and all 2D calls on the cockpit's canvases are timed. Row 20's rule: build the cache only if
asKnob costs over ~0.5 ms a frame.
  python3 tools/perf/cw/cw20a.py [--size gate] [--glass solid] [--id charge]"""
import sys, os, argparse
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs')); sys.path.insert(0, os.path.join(ROOT, 'tools', 'perf'))
WRAP = r'''(id)=>{window.__CW={on:false,fr:0,t0:0,t1:0,ops:0,opms:0,grad:0,arc:0};const W=window.__CW;
 /* asKnob lives inside asCockpit's closure: time every 2D call on the cockpit's canvases (an upper bound for asKnob) and count the
    radial gradients (one per knob drawn) and arcs */
 const cv=new Set(AS4CK.host?AS4CK.host.querySelectorAll('canvas'):[]),P=CanvasRenderingContext2D.prototype;
 for(const f of Object.getOwnPropertyNames(P)){const d=Object.getOwnPropertyDescriptor(P,f);if(!d||typeof d.value!=='function'||f==='constructor')continue;const o=d.value;
  P[f]=function(...a){if(!W.on||!cv.has(this.canvas))return o.apply(this,a);const t=performance.now();const r=o.apply(this,a);W.opms+=performance.now()-t;W.ops++;if(f==='createRadialGradient')W.grad++;else if(f==='arc')W.arc++;return r}}
 let v=0;const T=S.tracks.find(t=>t.inst&&t.inst.preset==='acen');
 /* the knob to drag: the first placed number whose change draws a knob (a radial gradient) */
 W.find=async()=>{const NB=AS4CK.ck.ids.numbers;const L=id!=='auto'?[id]:AS4CK.ck.placed().filter(k=>NB[k]);for(const k of L){W.on=true;W.grad=0;const N=NB[k];as4cSet(T,k,N[1]+(N[2]-N[1])*.37);AS4CK.ck.changed(k);
  await new Promise(r=>setTimeout(r,250));W.on=false;if(W.grad>0){W.id=k;break}}W.grad=W.ops=W.opms=W.arc=0;return W.id||null};
 W.go=()=>new Promise(res=>{const s0=AS4CK.ck&&AS4CK.ck.stats();W.d0=s0?s0.draws:0;W.c0=s0?s0.controls:0;W.on=true;W.t0=performance.now();const step=()=>{const t=performance.now();if(t-W.t0>4000){W.on=false;W.t1=t;const s1=AS4CK.ck&&AS4CK.ck.stats();W.draws=s1?s1.draws-W.d0:0;W.ctl=s1?s1.controls-W.c0:0;W.ema=s1?s1.ms:0;res(W);return}
  v=(v+1)%40;const N=AS4CK.ck.ids.numbers[W.id];as4cSet(T,W.id,N[1]+(N[2]-N[1])*v/40);AS4CK.ck.changed(W.id);W.fr++;requestAnimationFrame(step)};requestAnimationFrame(step)});
 return {canvases:cv.size,view:as4cView(),cockpit:!!AS4CK.ck,vis:AS4CK.vis}}'''

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--size', default='gate'); ap.add_argument('--glass', default='solid'); ap.add_argument('--id', default='auto'); a = ap.parse_args()
    from alsong import alsong
    from playwright.sync_api import sync_playwright
    from frame_budget import SIZES
    s = SIZES[a.size]
    src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
    with sync_playwright() as pw:
        b = pw.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], **({'executable_path': os.environ['AL_CHROME']} if os.environ.get('AL_CHROME') else {}))
        cx = b.new_context(viewport={'width': s['w'], 'height': s['h']}, device_scale_factor=s['dsf']); pg = cx.new_page()
        pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000); pg.wait_for_timeout(7000)
        pg.evaluate('c=>{AudioLab.run(c)}', open(os.path.join(ROOT, 'tools', 'perf', 'px_measure.js'), encoding='utf-8').read())
        pg.evaluate('o=>__PX.setup(o)', dict(zoom=s['zoom'], full=True, mixer=False, devices=True, settings=False, bars=0, beat=0, glass=a.glass))
        pg.evaluate("c=>AudioLab.run(c)", "runCommand('inst.acen.add');UI.as4View='cockpit';renderFx()"); pg.wait_for_timeout(2500)
        info = pg.evaluate('c=>AudioLab.run(c)', '(' + WRAP + ')(%r)' % a.id); print('setup', info); k = pg.evaluate('()=>__CW.find()'); print('knob dragged:', k)
        if not k: b.close(); sys.exit('no knob found')
        r = pg.evaluate('()=>__CW.go()'); b.close()
    sec = (r['t1'] - r['t0']) / 1000; fr = max(1, r['fr'])
    print('%.1f s, %d frames (%.0f fps); cockpit draws %d, control redraws %d, cockpit own draw time (ema) %.3f ms' % (sec, fr, fr / sec, r['draws'], r['ctl'], r['ema']))
    print('2D calls on the cockpit: %d, %.3f ms a frame; radial gradients (one per knob drawn) %d = %.1f a frame; arcs %d' % (r['ops'], r['opms'] / fr, r['grad'], r['grad'] / fr, r['arc']))
    print('upper bound for one knob redraw (all 2D time / control redraws): %.3f ms' % (r['opms'] / max(1, r['ctl'])))
    print('row 20 rule (build the knob cache if knobs cost > 0.5 ms a frame): the whole cockpit is', 'OVER' if max(r['opms'] / fr, r['opms'] / max(1, r['ctl'])) > 0.5 else 'below, so asKnob is below: not built')
if __name__ == '__main__': main()
