#!/usr/bin/env python3
# for: task MVW
"""Task MVW (Ilja 13 Dec 2026): dialogs and windows stay fully on screen and move when grabbed.
   python3 tools/ui-tests/taskMVW.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if 'task MVW' not in SRC:
    print('task MVW is not in this index.html yet: nothing to test'); sys.exit(0)
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + ('   ' + str(d)[:300] if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
def inside(r, W, H): return r['l'] >= -0.5 and r['t'] >= -0.5 and r['r'] <= W + 0.5 and r['b'] <= H + 0.5
with sync_playwright() as p:
    b = p.chromium.launch(executable_path=os.environ.get('CHROME'), args=['--autoplay-policy=no-user-gesture-required'])
    for scale in (100, 125, 150):
        W, H = (1600, 1000) if scale == 100 else (1100, 700)
        pg = b.new_page(viewport={'width': W, 'height': H}); logs = []
        pg.on('pageerror', lambda e: logs.append(str(e)[:240]))
        pg.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
        pg.add_init_script("localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,glassChecked:1,wsShow:false,scale:%d}))" % scale)
        pg.goto('https://app.test/index.html')
        pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1500)
        pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
        R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
        R("(()=>{for(let i=0;i<14;i++){addAudioTrack();const t=S.tracks[S.tracks.length-1];t.clips.push(mkClip({start:0,len:4,name:'x',notes:[]}))}window._t=S.tracks[3];changed(true)})()"); pg.wait_for_timeout(500)
        BOX = "(()=>{const r=document.querySelector('#cdlg .sheet').getBoundingClientRect();return{l:r.left,t:r.top,r:r.right,b:r.bottom}})()"
        # near the last track, pressed a while ago (no recent click)
        R("(trackDelAsk(_t),0)"); pg.wait_for_timeout(500)
        r = pg.evaluate(BOX); ok(inside(r, W, H), f'[{scale}%] delete pop-up fully on screen', r)
        print('ZOOM',R('ZOOM'));hd = pg.evaluate("(()=>{const e=document.querySelector('#hdrin .hdr[data-id=\"'+_t.id+'\"]');if(!e)return null;const r=e.getBoundingClientRect();return{t:r.top,b:r.bottom}})()")
        if hd: ok(r['b'] > hd['t'] - 200 and r['t'] < hd['b'] + 200, f'[{scale}%] pop-up is beside its track', (r, hd))
        # drag it by the body
        cx, cy = (r['l'] + r['r']) / 2, r['t'] + 6
        pg.mouse.move(cx, cy); pg.mouse.down(); pg.mouse.move(cx - 150, cy - 90, steps=6); pg.mouse.up(); pg.wait_for_timeout(100)
        r2 = pg.evaluate(BOX); ok(abs(r2['l'] - (r['l'] - 150)) < 6 or r['l'] - 150 < 8, f'[{scale}%] pop-up moves when grabbed', (r, r2))
        pg.mouse.move(cx - 150, cy - 90); pg.mouse.down(); pg.mouse.move(W + 500, H + 500, steps=6); pg.mouse.up(); pg.wait_for_timeout(100)
        r3 = pg.evaluate(BOX); ok(inside(r3, W, H), f'[{scale}%] cannot be dragged off screen', r3)
        pg.keyboard.press('Escape'); pg.wait_for_timeout(200)
        # centred dialog and a resize that makes the window smaller
        R("(askChoice('Close?','Some text '.repeat(10),[{label:'Cancel',v:null},{label:'OK',v:1,cls:'pri'}]),0)"); pg.wait_for_timeout(300)
        pg.set_viewport_size({'width': 500, 'height': 400}); pg.wait_for_timeout(400)
        r4 = pg.evaluate(BOX); ok(inside(r4, 500, 400), f'[{scale}%] fits after the window shrinks', r4)
        pg.keyboard.press('Escape'); pg.wait_for_timeout(200); pg.set_viewport_size({'width': W, 'height': H}); pg.wait_for_timeout(300)
        # settings
        R("(openSettings(),0)"); pg.wait_for_timeout(600)
        SB = "(()=>{const r=document.querySelector('#set .sheet').getBoundingClientRect();return{l:r.left,t:r.top,r:r.right,b:r.bottom}})()"
        s0 = pg.evaluate(SB); ok(inside(s0, W, H) or s0['r']-s0['l'] >= W-16, f'[{scale}%] Settings on screen', s0)
        x, y = s0['l'] + 30, s0['t'] + 8
        pg.mouse.move(x, y); pg.mouse.down(); pg.mouse.move(x + 60, y + 30, steps=5); pg.mouse.up(); pg.wait_for_timeout(100)
        s1 = pg.evaluate(SB); ok(inside(s1, W, H), f'[{scale}%] Settings moved and still inside', (s0, s1))
        pg.keyboard.press('Escape')
        ok(not logs, f'[{scale}%] no page errors', logs)
        pg.close()
    b.close()
print('FAILED: ' + '; '.join(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
