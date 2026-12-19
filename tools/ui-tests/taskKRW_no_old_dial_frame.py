"""No frame is ever painted with a device's dials outside their screen (Ilja, 15 Dec 2026, 12:52: the old dials flashed for about a quarter
of a second). After each step, every frame is checked right after it is painted: each visible device dial must sit in a laid-out row
(krwP parent, its lamp, a row screen) and show no round well.
  python3 tools/ui-tests/taskKRW_no_old_dial_frame.py [repo dir] [out dir]
# for: task KRW"""
import sys,os,mimetypes,json,time
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'../test-songs'));from alsong import alsong
from playwright.sync_api import sync_playwright
ROOT=os.path.abspath(sys.argv[1] if len(sys.argv)>1 else '.');OUT=sys.argv[2] if len(sys.argv)>2 else '/tmp/krw_flash';os.makedirs(OUT,exist_ok=True)
def serve(route):
    p=route.request.url.split('https://app.test/',1)[1].split('?')[0] or 'index.html'
    f=os.path.join(ROOT,p)
    if p.endswith('coi-serviceworker.js') or not os.path.isfile(f): return route.fulfill(status=404,body=b'')
    route.fulfill(status=200,body=open(f,'rb').read(),content_type=mimetypes.guess_type(f)[0] or 'application/octet-stream')
INIT=r"""
window.__FL={log:[],on:false,fr:0};
(function(){
 const bad=k=>{ if(!k.querySelector(':scope>svg'))return null; const r=k.getBoundingClientRect(); if(r.width<4||r.bottom<0||r.top>innerHeight||r.right<0||r.left>innerWidth)return null;
   if(k.closest('.lspL'))return null; if(!k.checkVisibility({visibilityProperty:true,opacityProperty:true}))return null;
   if(document.body.classList.contains('krwOff'))return null;
   const p=k.parentElement; if(!p.classList.contains('krwP'))return 'noP';
   if(k.classList.contains('dbxN')){const sv=k.querySelector(':scope>svg');return getComputedStyle(sv).boxShadow!=='none'?'well':null}/* task DBX: a plain dial has no screen and no lamp */
   if(!k._krwC)return 'noLamp';
   // row screen present among siblings?
   if(!p.querySelector(':scope>.kn>.krwR'))return 'noRow';
   const sv=k.querySelector(':scope>svg'); const cs=getComputedStyle(sv); if(cs.boxShadow!=='none')return 'well';
   return null};
 function chk(){ if(!__FL.on)return; __FL.fr++; const out={}; let n=0;
   for(const k of document.querySelectorAll('#fxin .dev .kn')){const b=bad(k); if(b){n++; out[b]=(out[b]||0)+1; if(!k.__seen)k.__seen=performance.now()}}
   if(n)__FL.log.push({t:Math.round(performance.now()),fr:__FL.fr,n,out,step:__FL.step});}
 function loop(){requestAnimationFrame(()=>{setTimeout(chk,0);loop()})} loop();
})();
"""
with sync_playwright() as p:
    b=p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'],executable_path=os.environ.get('PW_CHROME') or None)
    c=b.new_context(viewport={'width':1512,'height':900},device_scale_factor=1);pg=c.new_page();errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.route('https://app.test/**',alsong(serve))
    pg.add_init_script("window.LSP_DPR=1;localStorage.setItem('audiolab-ui',JSON.stringify(%s))"%json.dumps({'splash':False,'lat3':1}))
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html');pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=60000);pg.wait_for_timeout(2500)
    print('version',pg.evaluate("AudioLab.version"))
    pg.evaluate("()=>AudioLab.run('openDemoFractals')");pg.wait_for_timeout(5000)
    pg.evaluate("__FL.on=true")
    def step(name,js,wait=900):
        pg.evaluate("n=>__FL.step=n",name);pg.evaluate(js);pg.wait_for_timeout(wait)
    n=pg.evaluate("()=>document.querySelectorAll('#hdrin .hdr').length")
    for i in range(min(n,14)):
        step('track%d'%i,"""()=>{const h=document.querySelectorAll('#hdrin .hdr')[%d];h.scrollIntoView({block:'center'});h.dispatchEvent(new MouseEvent('mousedown',{bubbles:true}));h.dispatchEvent(new MouseEvent('mouseup',{bubbles:true}));h.click()}"""%i)
    step('resize',"()=>{}",10);pg.set_viewport_size({'width':1300,'height':860});pg.wait_for_timeout(900);pg.set_viewport_size({'width':1512,'height':900});pg.wait_for_timeout(900)
    # tab clicks
    for i in range(6):
        step('tab%d'%i,"""()=>{const t=[...document.querySelectorAll('#fxin [data-phpg],#fxin .dvTab,#fxin [role=tab]')];if(t[%d])t[%d].click()}"""%(i,i),500)
    log=pg.evaluate("__FL.log")
    by={}
    for e in log:
        by.setdefault(e['step'],[]).append(e)
    for k,v in by.items():print(k,'frames bad',len(v),'first',v[0],'last t-delta',v[-1]['t']-v[0]['t'])
    print('total bad frames',len(log),'of',pg.evaluate("__FL.fr"))
    print('errs',errs[:3])
    json.dump(log,open(f'{OUT}/log.json','w'))
    assert pg.evaluate("document.querySelectorAll('#fxin .krwR').length")>0,'no dial screens found'
    assert not errs,'page errors'
    assert not log,'frames painted with dials outside their screens: %d'%len(log)
    print('ok')
