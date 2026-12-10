# for: task RSL
import sys, os, json
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read()
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--use-angle=swiftshader","--enable-unsafe-swiftshader"])
    pg=b.new_context(viewport={'width':1600,'height':1000}).new_page(); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404,body='')))
    pg.add_init_script("if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c)
    R("openDemoFractals()"); pg.wait_for_timeout(4000)
    print('ver',R('VERSION'))
    r=json.loads(R("JSON.stringify((()=>{const a=arr.getBoundingClientRect();return[a.left,a.top,a.width,a.height,X0,AY,ZOOM]})())"))
    print(r)
    L,T=r[0],r[1]; x0=L+r[4]+60*1; y0=T+r[5]+10
    st=lambda:R("JSON.stringify({alt:RS&&RS.alt,moved:RS&&RS.moved,selr:!!SELR,rect:!!(RS&&RS.rect),n:SELCS.size})")
    pg.mouse.move(x0,y0); pg.mouse.down(button='right'); pg.mouse.move(x0+200,y0+120,steps=5); pg.wait_for_timeout(100)
    a=st(); print('marquee',a)
    pg.keyboard.down('Control'); pg.wait_for_timeout(100); b_=st(); print('ctrl down (no mouse move)',b_)
    pg.mouse.move(x0+300,y0+140,steps=3); pg.wait_for_timeout(100); c=st(); print('ctrl moved',c)
    pg.keyboard.up('Control'); pg.wait_for_timeout(100); d=st(); print('ctrl up',d)
    pg.mouse.up(button='right'); print(errs)
    A,B,C,D=map(json.loads,(a,b_,c,d))
    assert not A['alt'] and A['rect'] and not A['selr']
    assert B['alt'] and B['selr'] and not B['rect']
    assert C['alt'] and C['selr']
    assert not D['alt'] and D['rect'] and not D['selr']
    assert not errs; print('PASS')
