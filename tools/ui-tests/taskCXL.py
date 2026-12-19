#!/usr/bin/env python3
"""Task CXL (Ilja, 17 Dec 2026): Cortex that makes sense. Five tabs (Sound, Playing, Layers, Map, Train); the Microphone box is the first
   box of Sound; Listen switches Cortex to the microphone and pressing it again gives it back to the notes; the picture can be touched
   (drag = Morph or Map X/Y, a press on a corner = model menu, Harmonics drag = number of harmonics). Chrome's fake microphone.
   python3 tools/ui-tests/taskCXL.py [index.html]"""
# for: task CXL
import sys, os, json
from playwright.sync_api import sync_playwright
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info)
    else: FAIL.append(m); print('FAIL ', m, info)
src = open(IDX, encoding='utf-8').read()
with sync_playwright() as p:
    kw = {"executable_path": "/usr/bin/google-chrome"} if os.path.exists("/usr/bin/google-chrome") and not os.environ.get("CI") else {}
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required", "--use-fake-ui-for-media-stream", "--use-fake-device-for-media-stream"], **kw)
    ctx = b.new_context(viewport={"width": 1900, "height": 1000}, device_scale_factor=2); ctx.grant_permissions(["microphone"], origin="https://app.test")
    pg = ctx.new_page(); errs = []
    pg.on("pageerror", lambda e: errs.append(str(e)[:300]))
    pg.route("https://app.test/**", lambda r: r.fulfill(body=src, content_type="text/html"))
    pg.add_init_script("try{if(!sessionStorage.getItem('c1')){sessionStorage.setItem('c1','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,crxEng:true}))}}catch(e){}")
    pg.goto("https://app.test/"); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000); pg.wait_for_timeout(3000)
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("(()=>{S.tracks.length=0;const t=mkTrack('inst','cortex','Cx');S.tracks.push(t);selT=t.id;changed(true);renderFx();return 1})()"); pg.wait_for_timeout(900)
    D = "#fxin .dev[data-d=inst]"
    i = pg.evaluate("""()=>{const d=document.querySelector('%s'),m=d.querySelector('.cxm'),pg=d.querySelector('.phipg.on');
      return {tabs:[...d.querySelectorAll('.phitabs button,[data-phtab]')].map(x=>x.textContent.trim()).filter(Boolean),
        first:pg?[...pg.querySelectorAll('.phis')].map(s=>s.dataset.ps):[],micOn:!!(m&&m.closest('.phipg.on')),
        out:[...d.querySelectorAll('.phis[data-ps=glob] .kn')].map(k=>(k.dataset.c||'').split(':').pop()),srcIn:!!d.querySelector('.phis[data-ps=Tracking] select[data-phs=src]')}}""" % D)
    ok(i['first'][:2] == ['Microphone', 'Model'] and i['micOn'], 'Sound tab starts with the Microphone box, then Model', i['first'])
    ok(i['tabs'] == ['Sound', 'Playing', 'Layers', 'Map', 'Train'], 'five tabs: Sound, Playing, Layers, Map, Train', i['tabs'])
    ok(i['srcIn'] and 'src' not in i['out'], 'the input menu left the Output box (it sits with Tracking)', i['out'])
    I = "S.tracks[0].inst"
    G = json.loads(R("JSON.stringify(Object.assign({W:CRXTAB.w,H:CRXTAB.h},CXL_HOOKS.geo(CRXTAB.w,CRXTAB.h)))"))
    def cvr(): return pg.evaluate("()=>document.querySelector('#fxin canvas.phiviz').getBoundingClientRect().toJSON()")
    def pt(x, y):
        c = cvr(); return c['x'] + x / G['W'] * c['width'], c['y'] + y / G['H'] * c['height']
    def drag(a, bb):
        x, y = pt(*a); pg.mouse.move(x, y); pg.mouse.down(); x2, y2 = pt(*bb); pg.mouse.move((x + x2) / 2, (y + y2) / 2, steps=3); pg.mouse.move(x2, y2, steps=3); pg.wait_for_timeout(150)
        live = pg.evaluate("()=>{const k=document.querySelector('#fxin [data-c=\"fx:cx:morph\"] output');return k?k.textContent:''}"); pg.mouse.up(); pg.wait_for_timeout(250); return live
    # one model: a drag changes nothing; a press on corner B opens the model menu
    drag((G['x0'] + G['xw'] * .2, G['y0'] + 40), (G['x0'] + G['xw'] * .7, G['y0'] + 40))
    ok(R(I + ".morph") == 0, 'one model: dragging blends nothing', R(I + ".morph"))
    pg.mouse.click(*pt(G['x0'] + G['xw'], G['y0'])); pg.wait_for_timeout(400)
    items = pg.evaluate("()=>[...document.querySelectorAll('#ctxm [data-i]')].map(x=>x.textContent.trim())")
    ok(any('Psy bass' in x for x in items), 'a press on corner B opens the model menu', items[:6])
    pg.evaluate("()=>{const m=[...document.querySelectorAll('#ctxm [data-i]')].find(x=>x.textContent.trim()==='Psy bass');if(m)m.click()}"); pg.wait_for_timeout(600)
    ok(R(I + ".mb") == 'psy-bass', 'the menu puts the model on corner B', R(I + ".mb"))
    live = drag((G['x0'] + G['xw'] * .2, G['y0'] + 40), (G['x0'] + G['xw'] * .7, G['y0'] + 40))
    ok(R(I + ".morph") == 70, 'two models: dragging across sets Morph', R(I + ".morph"))
    ok('70' in live, 'the Morph dial follows while dragging', live)
    R("(()=>{%s.mc='proxima-beam';changed(false);renderFx();return 1})()" % I); pg.wait_for_timeout(600)
    drag((G['x0'] + G['xw'] * .5, G['y0'] + G['yh'] * .5), (G['x0'] + G['xw'] * .25, G['y0'] + G['yh'] * .8))
    xy = json.loads(R("JSON.stringify([%s.mapx,%s.mapy])" % (I, I)))
    ok(xy == [25, 80], 'three models: dragging sets Map X and Map Y', xy)
    R("(()=>{%s.dview='Harmonics';changed(false);renderFx();return 1})()" % I); pg.wait_for_timeout(500)
    drag((G['W'] * .3, G['top'] + 20), (G['W'] * .5, G['top'] + 30))
    ok(R(I + ".hcount") == 32, 'Harmonics: dragging sets how many harmonics play', R(I + ".hcount"))
    R("(()=>{%s.dview='Map';changed(false);renderFx();return 1})()" % I); pg.wait_for_timeout(400)
    ok(R(I + ".src") == 'MIDI', 'before Listen: notes play Cortex', R(I + ".src"))
    pg.click(D + ' [data-cxm=listen]'); pg.wait_for_timeout(1200)
    ok(R(I + ".src") == 'Audio' and R("CXM.on.size") == 1, 'Listen alone switches Cortex to the microphone', R(I + ".src"))
    pg.click(D + ' [data-cxm=listen]'); pg.wait_for_timeout(700)
    ok(R(I + ".src") == 'MIDI' and R("CXM.on.size") == 0, 'Listen again gives Cortex back to the notes', R(I + ".src"))
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], N[0] - N[1]))
sys.exit(1 if FAIL else 0)
