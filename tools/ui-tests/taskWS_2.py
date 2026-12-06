"""Task WS-2 (lane Q): the start screen's final drawing set (22, round 4) and the new PH4, a Mandelbrot zoom.
# for: index.html with tools/design-lab/ws/ws2_edit.py applied (WSR4)
Checks (at the user's size, 1254 x 651 CSS px at 1.75x = 2194 x 1139):
  - every drawing of WS.SET opens in the start screen, draws something animated and as a still picture (reduced motion), no errors
  - the Mandelbrot zoom: its levels fill in a few rows a call (no call over 6 ms after the first), then cost almost nothing; the still picture is complete at once
  - the splash's dipole hands over to one of the dipole versions that are on
  - closing stops the drawing (no animation frame, the cache dropped)
  - screenshots dark and Light of the Mandelbrot zoom and of a wide drawing (the shade behind the name)
  python3 tools/ui-tests/taskWS_2.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright
HERE = os.path.dirname(os.path.abspath(__file__))
IDX = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'index.html'))
OUT = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'out', 'taskWS_2'))
os.makedirs(OUT, exist_ok=True)
SRC = open(IDX, encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ck(name, ok, info=''):
    N[0] += 1
    if ok: N[1] += 1; print('  ok  ', name, '' if info == '' else info)
    else: FAIL.append(name); print('  FAIL', name, info)
INK = "(()=>{const c=WS.cv,g=c.getContext('2d'),d=g.getImageData(0,0,c.width,Math.min(c.height,Math.round(WS.F.B*WS.dpr))).data;let n=0;for(let i=3;i<d.length;i+=16)if(d[i]>8)n++;return n})()"

def run(reduce, tag):
    with sync_playwright() as p:
        b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
        ctx = b.new_context(viewport={'width': 1254, 'height': 651}, device_scale_factor=1.75, reduced_motion='reduce' if reduce else 'no-preference')
        ctx.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.endswith('/') else r.fulfill(status=404, body='')))
        ctx.add_init_script("localStorage.setItem('audiolab-ws-test','1')")
        pg = ctx.new_page(); errs = []
        pg.on('pageerror', lambda e: errs.append(str(e)[:300])); pg.on('console', lambda m: errs.append(m.text[:300]) if m.type == 'error' and '404' not in m.text else None)
        R = lambda c: pg.evaluate('c=>AudioLab.run(c)', c)
        J = lambda c: json.loads(R('JSON.stringify(' + c + ')'))
        pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=120000)
        pg.wait_for_function("()=>AudioLab.run('WS.on||!WS.pend')", timeout=30000); pg.wait_for_timeout(1500)
        if not reduce: R("UI.glassChecked=1;UI.pm={...UI.pm,user:true};UI.lkMotion='ambient';lkApply();UI.lite=false;applyLite();if(typeof AT==='object')AT.reduce=false;0")  # Motion: Ambient, Dark, no Reduce motion (headless starts in Light with reduce on); task QA 22: glassChecked and pm.user keep the first-start glass check from going light on a 2-core runner a few seconds in
        S = J('WS.SET')
        FG8 = ('fg1', 'fg2', 'fg3', 'fg4', 'fg5', 'fg6', 'fw1', 'fw2')  # task QA 22: SC H31 g put the eight Fortuan splash drawings on the list too (34)
        if not reduce: ck('the set: 22 drawings of WS-2, the Mandelbrot zoom among them, the 4 of WS-3 (26) and the 8 Fortuan drawings of SC H31 g (34)', (len(S) in (22, 26) or (len(S) == 34 and all(k in S for k in FG8))) and 'phFrac' in S and 'dipole' not in S and 'vdp' not in S and 'four' not in S and (len(S) == 22 or all(k in S for k in ('drum3', 'string3', 'hydro3', 'rose'))), len(S))
        bad = []
        for k in S:
            R(f"wsClose();localStorage.setItem('audiolab-ws-kind','{k}');wsOpen({{}});0"); pg.wait_for_timeout(1300 if not reduce else 400)
            n = R(INK); st = R('WS.still')
            if R('WS.kind') != k or n < 40 or st != reduce: bad.append([k, R('WS.kind'), n, st])
        ck(tag + ': every drawing opens and draws (' + ('still' if reduce else 'animated') + ')', not bad, bad)
        if not reduce:
            R("wsClose();localStorage.setItem('audiolab-ws-kind','phFrac');wsOpen({});0"); pg.wait_for_timeout(200)
            # the host draws every 32 ms; time the drawing calls themselves for 12 s
            R("(()=>{const f=WSR4.FN.phFrac;window.__ms=[];WSR4.FN.phFrac=function(){const a=performance.now();const r=f.apply(this,arguments);__ms.push(performance.now()-a);return r};window.__f=f})();0")
            R("WS.off=0;WS.t0=performance.now();0"); pg.wait_for_timeout(12000)
            m = J("(()=>{const L=__ms.slice(2),s=L.slice().sort((a,b)=>b-a);return{n:__ms.length,max:+(s[0]||0).toFixed(2),late:+(L.slice(-60).reduce((a,b)=>a+b,0)/60).toFixed(3),lv:Object.keys(WS.d.Z.lv).filter(k=>WS.d.Z.lv[k].done).length}})()")
            ck('the zoom fills its levels a few rows a call (max under 6 ms), then costs little', m['max'] < 6 and m['late'] < 1.5 and m['lv'] >= 4, m)
            R("WSR4.FN.phFrac=__f;0")
            pg.screenshot(path=os.path.join(OUT, 'mandel_dark.png'))
            R("WS.off=13-(performance.now()-WS.t0)/1000;0"); pg.wait_for_timeout(600); pg.screenshot(path=os.path.join(OUT, 'mandel_dark_13s.png'))
            R("wsClose();0"); pg.wait_for_timeout(300)
            ck('closed: no animation frame, the cache dropped', R("!WS.raf&&!WS.on&&!WS.d.Z"))
            R("localStorage.removeItem('audiolab-ws-kind');SPLBG.kind=()=>'dipole';UI.wsDraw=['dipP3','dipP4','moons'];0")
            pk = [R("wsClose();wsOpen({});WS.kind") for _ in range(6)]
            ck("the splash's dipole hands over to a dipole version that is on", all(k in ('dipP3', 'dipP4') for k in pk), pk)
            R("delete UI.wsDraw;wsClose();localStorage.setItem('audiolab-ws-kind','fsStack');wsOpen({});0"); pg.wait_for_timeout(1200)
            ck('a wide drawing gets the shade behind the name', R("WS.el.dataset.wide") == '1' and R("getComputedStyle(WS.el.querySelector('.wsLogo'),'::before').content") != 'none')
            pg.screenshot(path=os.path.join(OUT, 'wide_dark.png'))
            R("wsClose();UI.lite=true;applyLite();localStorage.setItem('audiolab-ws-kind','phFrac');wsOpen({});0"); pg.wait_for_timeout(800)
            pg.screenshot(path=os.path.join(OUT, 'mandel_light.png'))
            ck('Light: a still picture', R('WS.still') is True and R(INK) > 40)
            R("wsClose();UI.lite=false;applyLite();localStorage.removeItem('audiolab-ws-kind');0")
        else:
            R("wsClose();localStorage.setItem('audiolab-ws-kind','phFrac');wsOpen({});0"); pg.wait_for_timeout(400)
            ck('reduced motion: the Mandelbrot still is complete at once (level 0 at full size)', R("!!(WS.d.Z&&WS.d.Z.lv[0]&&WS.d.Z.lv[0].done&&WS.d.Z.lv[0].q===1)") and not R('WS.raf'))
            pg.screenshot(path=os.path.join(OUT, 'mandel_still.png'))
        ck(tag + ': no errors', not errs, errs)
        b.close()

run(False, 'motion'); run(True, 'reduce')
print('%d of %d' % (N[1], N[0]))
if FAIL: print('FAILED:', FAIL); sys.exit(1)
