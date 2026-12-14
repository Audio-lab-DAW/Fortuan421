"""task ISL: headless drag of the Interface size slider (python3 tools/edits/isl/isl_drag_check.py <repo>): prints the state at each stage and saves pictures. Needs playwright and /usr/bin/google-chrome."""
import sys, os, json
ROOT=sys.argv[1]
sys.path.insert(0, ROOT+'/tools/test-songs')
from alsong import alsong
from playwright.sync_api import sync_playwright
src=open(ROOT+'/index.html',encoding='utf-8').read()
OUT=os.environ.get('ISL_OUT','/tmp/')
def st(pg):
    return pg.evaluate("""()=>{const i=document.getElementById('setScale'),r=i.getBoundingClientRect(),s=document.getElementById('set'),w=s.querySelector('.setw').getBoundingClientRect();
      return {v:+i.value,bt:document.body.style.transform,sz:s.style.zoom,stf:s.style.transform,hz:document.documentElement.style.zoom||'1',wc:document.body.style.willChange,sl:[Math.round(r.left),Math.round(r.top),Math.round(r.width)],win:[Math.round(w.left),Math.round(w.top),Math.round(w.width),Math.round(w.height)],isl:AudioLab.run('JSON.stringify({a:ISL.a,zr:ISL.zr,k:ISL.k,ms:ISL.ms,n:ISL.n,sc:UI.scale,card:ISL.card&&ISL.card.className,drag:document.getElementById("set").className})')}}""")
with sync_playwright() as pw:
    b=pw.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required','--use-angle=swiftshader','--enable-unsafe-swiftshader'])
    cx=b.new_context(viewport={'width':1800,'height':1000},device_scale_factor=1)
    pg=cx.new_page(); errs=[]; pg.on('pageerror',lambda e:errs.append(str(e)[:200])); pg.on('console',lambda m: m.type=='error' and errs.append(m.text[:200]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(body=src,content_type='text/html')))
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version',timeout=180000); pg.wait_for_timeout(6000)
    print(pg.evaluate("()=>{try{AudioLab.run('openDemoFractals')}catch(e){return String(e)}}")); pg.wait_for_timeout(4000)
    print(pg.evaluate("()=>{try{return String(AudioLab.run(\"UI.scale=100;UI.scaleAuto=false;applyScale();SFB.open();SFB.go('layout','#setScale')\"))}catch(e){return String(e)}}")); pg.wait_for_timeout(2500)
    s0=st(pg); print('start',json.dumps(s0)); pg.screenshot(path=OUT+'isl0.png')
    x0,y0,w=s0['sl']; h=pg.evaluate("document.getElementById('setScale').getBoundingClientRect().height")
    fx=lambda v: x0+8+(w-16)*(v-75)/125; y=y0+h/2
    pg.mouse.move(fx(100),y); pg.mouse.down()
    for v in range(100,151,2): pg.mouse.move(fx(v),y); pg.wait_for_timeout(16)
    s1=st(pg); print('mid-drag',json.dumps(s1)); pg.screenshot(path=OUT+'isl1.png')
    pg.wait_for_timeout(1500)
    s2=st(pg); print('after rest',json.dumps(s2)); pg.screenshot(path=OUT+'isl2.png')
    for v in range(150,124,-1): pg.mouse.move(fx(v),y); pg.wait_for_timeout(16)
    s3=st(pg); print('drag back',json.dumps(s3)); pg.screenshot(path=OUT+'isl3.png')
    pg.mouse.up(); pg.wait_for_timeout(2500)
    s4=st(pg); print('released',json.dumps(s4)); pg.screenshot(path=OUT+'isl4.png')
    print('report:',pg.evaluate("AudioLab.run('ISL.txt()')"))
    # keyboard
    pg.keyboard.press('ArrowRight'); pg.wait_for_timeout(1500); print('key',json.dumps(st(pg)))
    print('errors',errs[:6]); b.close()
