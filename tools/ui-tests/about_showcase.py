"""About window showcase "Under the hood" (v0.209, task AD; selectors follow the new About window of v0.225, task AB1): collapsed and expanded, normal and Light mode, no page errors,
no em dashes, no sideways scroll, Settings > General > About opens it.
  python3 tools/ui-tests/about_showcase.py [repo dir] [out dir] [width] [height]"""
import sys,os,mimetypes,json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright
ROOT=os.path.abspath(sys.argv[1] if len(sys.argv)>1 else '.');OUT=sys.argv[2] if len(sys.argv)>2 else '.';W=int(sys.argv[3]) if len(sys.argv)>3 else 1500;H=int(sys.argv[4]) if len(sys.argv)>4 else 950
def serve(route):
    p=route.request.url.split('https://app.test/',1)[1].split('?')[0] or 'index.html'
    f=os.path.join(ROOT,p)
    if p.endswith('coi-serviceworker.js') or not os.path.isfile(f): return route.fulfill(status=404,body=b'')
    route.fulfill(status=200,body=open(f,'rb').read(),content_type=mimetypes.guess_type(f)[0] or 'application/octet-stream')
with sync_playwright() as p:
    b=p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    for mode in ['normal','light']:
        lite = mode=='light'
        c=b.new_context(viewport={'width':W,'height':H},device_scale_factor=1);pg=c.new_page();errs=[]
        pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.route('https://app.test/**',alsong(serve))
        pg.add_init_script("localStorage.setItem('audiolab-ui',JSON.stringify(%s))"%json.dumps({'splash':False,'lat3':1,'lite':lite,'liteMan':lite}))
        pg.goto('https://app.test/index.html');pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=60000);pg.wait_for_timeout(2500)
        pg.evaluate("l=>AudioLab.run('UI.lite='+l+';UI.liteMan='+l+';applyLite()')", 'true' if lite else 'false');pg.wait_for_timeout(300)
        print(mode,'version',pg.evaluate("()=>AudioLab.version"),'lite',pg.evaluate("()=>document.body.classList.contains('lite')"),'errors on load',errs)
        pg.evaluate("()=>{const n=document.getElementById('liteNote');n&&n.remove()}")
        pg.evaluate("()=>AudioLab.run('UI.abaX=false;showAbout()')");pg.wait_for_timeout(1500)
        pg.screenshot(path=f'{OUT}/ad_{mode}_{W}_collapsed.png')
        # task QA 1: v0.359 (live fix "simpler About") removed the All features button (#abMore) and its expanded list; the window is one view now
        nT=pg.evaluate("()=>document.querySelectorAll('#splash .abT').length");sc=pg.evaluate("()=>{const s=document.getElementById('splash');return [s.clientHeight,s.scrollHeight]}")
        print(' tiles',nT,'more button',pg.evaluate("()=>!!document.getElementById('abMore')"),'scrollH',sc);assert nT>0,'no Under the hood tiles'
        pg.evaluate("()=>document.getElementById('splash').scrollTo(0,99999)");pg.wait_for_timeout(400)
        pg.screenshot(path=f'{OUT}/ad_{mode}_{W}_end.png')
        em=pg.evaluate("()=>document.querySelector('#splash .abC').textContent.includes('\u2014')");ox=pg.evaluate("()=>{const s=document.getElementById('splash');return s.scrollWidth-s.clientWidth}")
        print(' emdash',em,'overflowX',ox);assert not em,'em dash in the About text';assert ox<=0,'sideways scroll %s'%ox
        pg.keyboard.press('Escape');pg.wait_for_timeout(800)
        cl=pg.evaluate("()=>!document.getElementById('splash')");print(' closed',cl);assert cl,'Escape did not close the About window'
        if mode=='normal':
            pg.evaluate("()=>AudioLab.run(\"openSettings('general')\")");pg.wait_for_timeout(600)
            pg.evaluate("()=>document.getElementById('genHood').scrollIntoView()");pg.wait_for_timeout(300)
            pg.screenshot(path=f'{OUT}/ad_settings.png')
            pg.click('#genHood');pg.wait_for_timeout(1200)
            gh=pg.evaluate("()=>!!document.querySelector('#splash.ab .abF')");print(' genHood opens about',gh);assert gh,'Settings > General > About did not open it'
        print(' errors after',errs);assert not errs,errs
        c.close()
