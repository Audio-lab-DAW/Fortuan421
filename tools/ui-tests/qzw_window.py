# for: task QZW
# The redesigned Quantize window: fits without scrolling, keys and switch work, slots, timing screen, light room, off switch.
import sys, os, json
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read(); SHOT=os.environ.get('SHOT')
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--use-angle=swiftshader","--enable-unsafe-swiftshader"])
    pg=b.new_context(viewport={'width':1600,'height':1000},device_scale_factor=2).new_page(); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404,body='')))
    pg.add_init_script("window.LSP_DPR=1;if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c); J=lambda c:json.loads(R("JSON.stringify("+c+")"))
    R("openDemoFractals()"); pg.wait_for_timeout(3000)
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);S.bpm=120;c.off=0;c.notes=Array.from({length:40},(_,i)=>({p:60+(i*5)%12,s:Math.max(0,i*.25+Math.sin(i*7.3)*.07+.02),l:.2,v:.8}));openPR(t,c);PR.snap=.25;Object.assign(PQZ.o,{g:0,mod:'s',str:100,sw:50,st:true,en:false,ln:false,rg:0,ob:0,ch:true,kf:0,src:'grid',au:false,rec:false});UI.qzwP={};focusArea='pr';pqzOpen()})()"); pg.wait_for_timeout(600)
    Q=lambda s:pg.evaluate("s=>{const e=document.querySelector(s);return e?[e.clientHeight,e.scrollHeight,e.className]:null}",s)
    f=Q('#feelP'); assert f and 'qzwQ' in f[2]; f=Q('#feelP .fb'); assert f[1]<=f[0]+1,f   # no scrolling
    assert pg.query_selector('#feelP select[data-qzg]') and not pg.query_selector('#feelP input[type=checkbox]')  # task QLT: the grid is a drop-down again
    assert pg.evaluate("document.querySelectorAll('#feelP .qzwV svg path').length")>=5
    # the recording switch
    pg.click('#feelP [data-qzt=rec]'); pg.wait_for_timeout(100); assert R("PQZ.o.rec")==True and pg.get_attribute('#feelP [data-qzt=rec]','aria-checked')=='true'
    pg.click('#feelP [data-qzt=rec]'); assert R("PQZ.o.rec")==False
    # move keys: the last one stays on
    pg.click('#feelP [data-qzt=en]'); assert R("PQZ.o.en")==True; pg.click('#feelP [data-qzt=st]'); pg.click('#feelP [data-qzt=en]'); assert R("PQZ.o.st")==True
    # grid keys and tuplets
    pg.select_option('#feelP select[data-qzg]','0.5'); pg.select_option('#feelP select[data-qzm]','t'); pg.wait_for_timeout(100); assert R("pqzName()")=='1/8 triplet'
    # slots: save, change, load
    pg.click('#feelP [data-qzs=A]'); pg.wait_for_timeout(100); assert R("!!UI.qzwP.A")
    pg.eval_on_selector("#feelP [data-pq=str]","e=>{e.value=40;e.dispatchEvent(new Event('input',{bubbles:true}))}"); assert R("PQZ.o.str")==40
    n0=pg.evaluate("QZW_HOOKS.info().strips"); pg.eval_on_selector("#feelP [data-pq=sw]","e=>{e.value=60;e.dispatchEvent(new Event('input',{bubbles:true}))}"); assert pg.evaluate("QZW_HOOKS.info().strips")==n0+1
    pg.click('#feelP [data-qzs=A]'); pg.wait_for_timeout(100); assert R("PQZ.o.str")==100 and R("PQZ.o.sw")==50
    # sources
    pg.click('#feelP [data-pqs=groove]'); pg.wait_for_timeout(100); assert pg.query_selector('#feelP select[data-pq=gv]'); f=Q('#feelP .fb'); assert f[1]<=f[0]+1,f
    pg.click('#feelP [data-pqs=grid]'); pg.wait_for_timeout(700)
    assert pg.query_selector('#feelP>.lspL'), 'light room'
    if SHOT: pg.screenshot(path=SHOT+'/qzw.png')
    pg.click('#feelP [data-pq=go]'); pg.wait_for_timeout(100)
    # off switch = the old panel
    R("QZW.on=false;feelDraw()"); pg.wait_for_timeout(100); assert pg.query_selector('#feelP select[data-pq=gs]') and 'qzwP' not in Q('#feelP')[2]
    print(errs); assert not errs; print('PASS')
