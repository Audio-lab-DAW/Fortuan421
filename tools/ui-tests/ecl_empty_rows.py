# for: task ECL
import sys, os, json
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read()
OUT=os.environ.get('OUT','/tmp/ecl_rows.png')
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
    # empty every track of its clips so all rows are empty, view from the start
    R("(()=>{S.tracks.forEach(t=>{t.clips=[]});V.x=-12;V.y=0;changed(false)})()"); pg.wait_for_timeout(1500)
    n=R("S.tracks.filter(t=>!t.clips.length).length"); print('empty rows',n)
    R('V.y=Math.max(0,TOTH-300);dirty=true');pg.wait_for_timeout(800);pg.screenshot(path=OUT); print('shot',OUT)
    # drawn text check: no hint string reaches fillText
    R("(()=>{window.__ft=[];const f=CanvasRenderingContext2D.prototype.fillText;CanvasRenderingContext2D.prototype.fillText=function(t){window.__ft.push(String(t));return f.apply(this,arguments)};})()")
    R("changed(false)"); pg.wait_for_timeout(1000)
    ft=json.loads(R("JSON.stringify(window.__ft)"))
    bad=[t for t in ft if 'Drop audio' in t or 'Double-click to add' in t or 'Return track:' in t or 'Group: its' in t]
    print('hints drawn',bad,'errs',errs)
    assert not bad and not errs; print('PASS')
