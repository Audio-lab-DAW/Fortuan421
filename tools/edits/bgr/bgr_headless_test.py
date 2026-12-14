#!/usr/bin/env python3
# for: task BGR
"""Headless check of the background rules with a fake desktop app (window focus / visible / minimised messages, window moves):
behind = about 30 frames a second in even steps, minimised = no frames, timers keep running while playing, no freeze with a
controller connected, the simulated Push answers in front, behind and minimised. python3 tools/edits/bgr/bgr_headless_test.py
Needs: pip install playwright, /usr/bin/google-chrome."""
import sys, os, json
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
src = open(os.path.join(ROOT, 'index.html'), encoding='utf-8').read()
ok = True
def check(c, m):
    global ok
    print(('ok   ' if c else 'FAIL ') + m); ok = ok and c
FAKE = r"""(()=>{const L=new Set();let st={focused:true,visible:true,minimized:false};Document.prototype.hasFocus=function(){return !!st.focused};window.__host={set(s){st={...st,...s};for(const f of L)try{f({...st})}catch(e){}},sent:[]};
 window.audiolabDesktop={activity:{on(f){L.add(f);return()=>L.delete(f)},get:()=>Promise.resolve({...st}),set(s){window.__host.sent.push(s)}},
  bmk:{win:async(a,ms)=>{if(a==='cover')__host.set({focused:false,visible:true,minimized:false});else if(a==='min')__host.set({focused:false,visible:false,minimized:true});else __host.set({focused:true,visible:true,minimized:false});
   if(a!=='restore'&&a!=='state')setTimeout(()=>__host.set({focused:true,visible:true,minimized:false}),ms);return{ok:true,...st,full:false,ms:5}}}}})()"""
with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--autoplay-policy=no-user-gesture-required', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'], headless=True)
    ctx = b.new_context(viewport={'width': 1600, 'height': 950}); ctx.add_init_script(FAKE)
    pg = ctx.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=src, content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=180000)
    pg.wait_for_function('()=>performance.now()>16500', timeout=60000)   # AO's start-up grace
    fr = '()=>BGR_HOOKS.frames()'
    def rate(ms=3000):
        a = pg.evaluate(fr); pg.wait_for_timeout(ms); return (pg.evaluate(fr) - a) * 1000 / ms
    pl = pg.evaluate('()=>{const p=BGR_HOOKS.play(true,true);window.__tk=0;setInterval(()=>__tk++,100);return p}'); pg.wait_for_timeout(1500); check(pl, 'playing')
    pg.wait_for_timeout(2500); front = rate(); check(front > 20, f'in front, playing: {front:.0f} frames/s (software drawing here: the cap of 30 behind is checked below)')
    pg.evaluate('()=>{__host.set({focused:false,visible:true,minimized:false});dispatchEvent(new Event("blur"))}'); pg.wait_for_timeout(1200)
    i = pg.evaluate('()=>BGR_HOOKS.info()'); check(i['behind'] and not i['gate'], 'behind: BGR on, frames not shut ' + json.dumps(i))
    pg.evaluate('()=>{window.__fi=[];let l=0;const f=t=>{if(!BGR_HOOKS.st.on)return;if(l)__fi.push(t-l);l=t;requestAnimationFrame(f)};requestAnimationFrame(f)}')
    beh = rate(); c = pg.evaluate('()=>AudioLab.run("(window.OMT_HOOKS&&UI.omtBg!==false&&window.MTC&&MTC.cap?MTC.cap.c:0)")') or 0
    # task OMT: a frame that costs more than ~27 ms gets one free refresh after it behind (timers and controllers keep their turn), so a slow machine draws about 1000/(cost+17) a second
    lo = min(24, front * .85) if c <= 27 else min(24, .8 * 1000 / (c + 17.5))
    check(lo <= beh <= 31, f'behind, playing: {beh:.1f} frames/s (30, or what this machine draws; frame cost {c:.0f} ms)')
    t0 = pg.evaluate('()=>__tk'); pg.evaluate('()=>{__host.set({focused:false,visible:false,minimized:true})}'); pg.wait_for_timeout(1200)
    i0 = pg.evaluate('()=>BGR_HOOKS.info()'); print('at minimise', json.dumps(i0)); mn = rate(); i = pg.evaluate('()=>BGR_HOOKS.info()'); check(i['playing'], 'still playing when minimised'); check(mn < 1, f'minimised: {mn:.1f} frames/s, gate shut ' + json.dumps(i))
    pg.wait_for_timeout(3000); t1 = pg.evaluate('()=>__tk'); check(t1 - t0 > 50, f'minimised while playing: timers ran ({t1-t0} ticks of 100 ms in ~7 s)')
    check(any(s.get('playing') for s in pg.evaluate('()=>__host.sent')), 'desktop app told to keep awake while away')
    # nothing plays, a controller (simulated Push) connected: no freeze, however long
    pg.evaluate('()=>BGR_HOOKS.play(false)'); pg.evaluate('()=>BMK_HOOKS.sim(true)')
    pg.wait_for_timeout(25000); i = pg.evaluate('()=>BGR_HOOKS.info()'); check(i['lv'] == 1, 'minimised, stopped, Push connected 25 s: not frozen ' + json.dumps(i))
    pg.evaluate('()=>BMK_HOOKS.sim(false)'); pg.wait_for_timeout(25000); i = pg.evaluate('()=>BGR_HOOKS.info()'); check(i['lv'] == 2, 'minimised, stopped, no controller: frozen as before ' + json.dumps(i))
    pg.evaluate('()=>{__host.set({focused:false,visible:true,minimized:false})}'); pg.wait_for_timeout(1500)
    pg.evaluate('()=>{window.__fi=[];let l=0;const f=t=>{if(!BGR_HOOKS.st.on)return;if(l)__fi.push(t-l);l=t;requestAnimationFrame(f)};requestAnimationFrame(f)}')
    i = pg.evaluate('()=>BGR_HOOKS.info()'); beh2 = rate();
    fi = sorted(pg.evaluate('()=>__fi')); check(len(fi) > 40 and fi[int(len(fi) * .9)] < 36 and fi[int(len(fi) * .1)] > 30, f'behind: even steps, intervals 10-90 % {fi[int(len(fi)*.1)]:.1f}-{fi[int(len(fi)*.9)]:.1f} ms')
    check(i['behind'] and i['lv'] == 1 and 24 <= beh2 <= 34, f'behind again, stopped: no freeze, {beh2:.1f} frames/s ' + json.dumps(i))
    pg.evaluate('()=>{__host.set({focused:true,visible:true,minimized:false});dispatchEvent(new Event("focus"))}'); pg.wait_for_timeout(1500)
    i = pg.evaluate('()=>BGR_HOOKS.info()'); fr2 = rate(); check(not i['behind'] and i['lv'] == 0 and fr2 > 40, f'front again: {fr2:.0f} frames/s ' + json.dumps(i))
    # the simulated Push answers in all three states
    res = pg.evaluate('''async()=>{const d=BMK_HOOKS.sim(true),out={};const P=BMK_HOOKS.pushRes;const go=async k=>{const n0=P().length;for(let i=0;i<4;i++){BMK_HOOKS.pad(d,36+i,k);await new Promise(r=>setTimeout(r,500))}out[k]=P().slice(n0).map(x=>Math.round(x.ms*10)/10)};
      await go('front');__host.set({focused:false,visible:true,minimized:false});dispatchEvent(new Event('blur'));await new Promise(r=>setTimeout(r,800));await go('behind');
      __host.set({focused:false,visible:false,minimized:true});await new Promise(r=>setTimeout(r,800));await go('min');__host.set({focused:true,visible:true,minimized:false});dispatchEvent(new Event('focus'));BMK_HOOKS.sim(false);return out}''')
    for k in ('front', 'behind', 'min'):
        v = res.get(k) or []; check(len(v) >= 3 and max(v) < 50, f'Push {k}: answers {v} ms')
    check(not errs, 'no page errors ' + json.dumps(errs[:3]))
    b.close()
sys.exit(0 if ok else 1)
