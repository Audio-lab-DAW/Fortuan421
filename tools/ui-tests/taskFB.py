"""Task FB (Fortuan branding, the rest): no visible "AudioLab" left and the 4:2:1 marks move calmly.
Checks:
  - no visible "AudioLab" / "Audio Lab" text, title, tooltip or label in the main view, Settings (with its card), About (all three tabs),
    the start screen and the update window (code names and the older .audiolab file type are not counted)
  - the Settings card: the moving mark from above, "Fortuan" and "4 : 2 : 1", the old drawing gone; About: the gravity circles canvas, the still mark hidden,
    "Fortuan" over "4 : 2 : 1"; the update window's tile and the start screen's mark move
  - the loop: at most 30 pictures a second; nothing drawn with Settings closed, the card scrolled out of view, the window not focused or hidden;
    with Reduce motion one still picture at phi = 0 and no frames
  python3 tools/ui-tests/taskFB.py [index.html]"""
# for: task FB
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = open(os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'index.html')), encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ck(name, ok, info=''):
    N[0] += 1
    if ok: N[1] += 1; print('  ok  ', name)
    else: FAIL.append(name); print('  FAIL', name, info)
SCAN = r"""()=>{const re=/audio\s?lab/i,hits=[],clean=t=>String(t||'').replace(/\.audiolab\b/gi,'').replace(/serve_audiolab|AudioLab-Studio\.html/g,'');
 const vis=e=>{for(let p=e;p&&p.nodeType===1;p=p.parentElement){const s=getComputedStyle(p);if(s.display==='none'||s.visibility==='hidden'||p.hidden)return false}return true};
 const w=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT);let n;while(n=w.nextNode()){const p=n.parentElement;if(!p||/SCRIPT|STYLE|TEXTAREA/.test(p.tagName))continue;if(re.test(clean(n.textContent))&&vis(p))hits.push(p.tagName+'.'+p.className+': '+n.textContent.trim().slice(0,80))}
 for(const e of document.querySelectorAll('[title],[aria-label],[placeholder],[alt]'))for(const a of['title','aria-label','placeholder','alt']){const v=e.getAttribute(a);if(v&&re.test(clean(v))&&vis(e))hits.push(e.tagName+' @'+a+': '+v.slice(0,80))}
 for(const e of document.querySelectorAll('.wm'))if(vis(e)&&/audio\s*lab/i.test(e.textContent.replace(/\s/g,'')))hits.push('wordmark: '+e.textContent);
 if(re.test(document.title))hits.push('title: '+document.title);return hits}"""
def page(b, **kw):
    ctx = b.new_context(viewport={'width': 1254, 'height': 651}, device_scale_factor=1.75, **kw)
    pg = ctx.new_page(); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.on('console', lambda m: errs.append(m.text[:200]) if (m.type == 'error' and 'fetching the script' not in m.text and 'Failed to load' not in m.text) or 'Fortuan mark' in m.text else None)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404, body='')))
    pg.add_init_script("localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,wsShow:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    try: pg.wait_for_function("()=>!document.getElementById('splash')", timeout=30000)
    except Exception: pass
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("(typeof pmSetOn==='function'&&pmSetOn(false),1)"); pg.evaluate("()=>{const n=document.getElementById('liteNote');n&&n.remove()}"); pg.wait_for_timeout(500)
    return ctx, pg, R, errs
CARD = "()=>{const n=document.getElementById('setNav');n.scrollTop=n.scrollHeight}"
NOW = "FBMK.n"
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    ctx, pg, R, errs = page(b)
    print('visible text')
    ck('main view: no AudioLab', not pg.evaluate(SCAN), pg.evaluate(SCAN))
    R("openSettings('general')"); pg.wait_for_timeout(600); pg.evaluate(CARD); pg.wait_for_timeout(600)
    ck('Settings: no AudioLab', not pg.evaluate(SCAN), pg.evaluate(SCAN))
    c = json.loads(R("JSON.stringify((()=>{const el=document.querySelector('#setNav .navAtom'),b=el.querySelector('b'),nab=el.querySelector('canvas.nab'),m=el.querySelector('canvas.fbmC');return{t:b.innerText.replace(/\\s+/g,' ').trim(),nab:nab?getComputedStyle(nab).display:'none',m:!!m&&m.clientWidth>40,reg:FBMK.e.some(e=>e.cv===m&&e.vis)}})())"))
    ck('Settings card: Fortuan and 4 : 2 : 1', c['t'] == 'Fortuan 4 : 2 : 1', c)
    ck('Settings card: the old drawing hidden, the mark shown and on the loop', c['nab'] == 'none' and c['m'] and c['reg'], c)
    print('the loop')
    n0 = R(NOW); ph0 = R("FBMK.ph"); pg.wait_for_timeout(2000); n1 = R(NOW); ph1 = R("FBMK.ph"); fps = (n1 - n0) / 2
    ck('Settings open: the mark moves, at most 30 pictures a second', 0 < fps <= 31 and ph1 != ph0, [fps, ph0, ph1])  # (task API-75) was 3 <= fps: a slow runner draws 2 a second; the phase change shows it moves
    ck('one outer lap per 24 s (phi grows 15 degrees a second)', 5 < (ph1 - ph0) % 360 < 40, ph1 - ph0)
    pg.evaluate("()=>dispatchEvent(new Event('blur'))"); pg.wait_for_timeout(300); n0 = R(NOW); pg.wait_for_timeout(1000); n1 = R(NOW)
    ck('window not focused: nothing drawn', n0 == n1, [n0, n1])
    pg.evaluate("()=>dispatchEvent(new Event('focus'))"); pg.wait_for_timeout(800); n2 = R(NOW)
    ck('focused again: it moves again', n2 > n1, [n1, n2])
    pg.evaluate("()=>{Object.defineProperty(document,'hidden',{configurable:true,get:()=>true});document.dispatchEvent(new Event('visibilitychange'))}"); pg.wait_for_timeout(300)
    n0 = R(NOW); pg.wait_for_timeout(1000); n1 = R(NOW); ck('window hidden: nothing drawn', n0 == n1, [n0, n1])
    pg.evaluate("()=>{delete document.hidden;document.dispatchEvent(new Event('visibilitychange'))}"); pg.wait_for_timeout(500)
    pg.evaluate("()=>{const n=document.getElementById('setNav'),c=n.querySelector('.navAtom'),sp=document.createElement('div');sp.id='fbsp';sp.style.cssText='height:1600px;flex:none';n.insertBefore(sp,c);n.scrollTop=0}")
    pg.wait_for_timeout(500)
    for _ in range(20):  # (task API-75) a slow runner reports the card out of view late: wait for it (up to 4 s), then count
        if not R("FBMK.e.some(e=>e.cv.closest&&e.cv.closest('#setNav')&&e.vis)"): break
        pg.wait_for_timeout(200)
    n0 = R(NOW); pg.wait_for_timeout(1000); n1 = R(NOW); ck('card scrolled out of view: nothing drawn', n0 == n1, [n0, n1])
    pg.evaluate("()=>{document.getElementById('fbsp').remove()}")
    R("closeSet()"); pg.wait_for_timeout(500); n0 = R(NOW); pg.wait_for_timeout(1000); n1 = R(NOW); ck('Settings closed: nothing drawn', n0 == n1, [n0, n1])
    ck('Settings closed: no frame asked for', R("FBMK.raf") == 0, R("FBMK.raf"))
    print('About')
    R("UI.abaX=false;showAbout()"); pg.wait_for_timeout(1500)
    a = json.loads(R("JSON.stringify((()=>{const s=document.querySelector('#splash.ab2'),cv=s&&s.querySelector('canvas.fbmAb'),at=s&&s.querySelector('.abAtom'),w=s&&s.querySelector('.abW');return{cv:!!cv&&FBMK.e.some(e=>e.cv===cv&&e.vis),at:at?getComputedStyle(at).visibility:'',t:w?w.innerText.replace(/\\s+/g,' ').trim():'',col:getComputedStyle(w.querySelector('.ovLg')).flexDirection}})())"))
    ck('About: the moving system with the gravity circles, the still mark hidden', a['cv'] and a['at'] == 'hidden', a)
    ck('About: Fortuan over 4 : 2 : 1', a['t'] == 'Fortuan 4 : 2 : 1' and a['col'] == 'column', a)
    n0 = R(NOW); pg.wait_for_timeout(1000); ck('About: it moves', R(NOW) > n0)
    ck('About: no AudioLab', not pg.evaluate(SCAN), pg.evaluate(SCAN))
    for i, tab in enumerate(['#ab2dTabD', '#ab2dTabE']):
        try: pg.click(tab); pg.wait_for_timeout(1200); ck('About tab %s: no AudioLab' % tab, not pg.evaluate(SCAN), pg.evaluate(SCAN))
        except Exception as e: ck('About tab %s opens' % tab, False, str(e)[:200])
    pg.keyboard.press('Escape'); pg.wait_for_timeout(600)
    print('start screen and update window')
    R("wsOpen({})"); pg.wait_for_timeout(1500)
    ck('start screen: no AudioLab', not pg.evaluate(SCAN), pg.evaluate(SCAN))
    ck('start screen: the lockup mark is on the loop', R("FBMK.e.some(e=>e.cv.classList.contains('ovLgM')&&e.vis)"))
    ck('start screen: Fortuan 4 : 2 : 1', R("document.querySelector('#wsS .wsLogo').innerText.replace(/\\s+/g,' ').trim()") == 'Fortuan 4 : 2 : 1')
    pg.keyboard.press('Escape'); pg.wait_for_timeout(600)
    R("updOpen()"); pg.wait_for_timeout(1200)
    ck('update window: no AudioLab', not pg.evaluate(SCAN), pg.evaluate(SCAN))
    ck('update window: the tile mark is on the loop', R("FBMK.e.some(e=>e.cv.closest&&e.cv.closest('.nbftm')&&e.vis)"))
    ck('no console errors', not errs, errs[:5]); ctx.close()
    print('Reduce motion')
    ctx, pg, R, errs = page(b, reduced_motion='reduce')
    R("openSettings('general')"); pg.wait_for_timeout(600); pg.evaluate(CARD); pg.wait_for_timeout(800)
    # (task API-75) a slow runner draws the still picture late: wait for it (up to 6 s), then check that no more frames come
    for _ in range(30):
        if (R(NOW) or 0) >= 1: break
        pg.wait_for_timeout(200)
    n0 = R(NOW); pg.wait_for_timeout(1200); n1 = R(NOW)
    ck('Reduce motion: one still picture at phi = 0, no frames', n0 == n1 and n0 >= 1 and R("FBMK.e.filter(e=>e.vis).every(e=>e.ph===0)"), [n0, n1])
    ck('Reduce motion: no console errors', not errs, errs[:5]); ctx.close()
    b.close()
print('%d of %d checks pass' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
