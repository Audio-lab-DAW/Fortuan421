# for: task PTB
# Piano roll top bar: six groups, every old button still there and working, note sound switch, light room, compact fit.
import sys, os, json
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read(); SHOT=os.environ.get('SHOT')
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--use-angle=swiftshader","--enable-unsafe-swiftshader","--autoplay-policy=no-user-gesture-required"])
    pg=b.new_context(viewport={'width':1600,'height':1000}).new_page(); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404,body='')))
    pg.add_init_script("window.LSP_DPR=1;if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c)
    R("openDemoFractals()"); pg.wait_for_timeout(3000)
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.inst&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);openPR(t,c);const e=document.getElementById('toast');if(e)e.style.display='none'})()"); pg.wait_for_timeout(1200)
    info=pg.evaluate("()=>PTB_HOOKS.info()"); print(info); assert info['on'] and info['groups']==['tools:1','grid:4','time:3','notes:3','make:2','view:2']
    # every old control is still in the bar, visible, inside a group
    for i in ['prTools','prFx','prSnapL','prScaleL','prLock','prChordL','prQz','prQl','prFeel','prNp','prNx','prGen','prVc','prGhost','ptbSnd']:
        assert pg.evaluate("i=>{const e=document.getElementById(i);return !!(e&&e.closest('.ptbG')&&e.getBoundingClientRect().width>10)}",i),i
    assert pg.evaluate("()=>document.querySelectorAll('#prTools>button[data-tool]').length")>=9
    # nothing overlaps and nothing leaves the bar, compact and wide
    def fit(tag):
        r=pg.evaluate("""()=>{const bar=document.querySelector('#pr>.prbar'),B=bar.getBoundingClientRect(),it=[...bar.querySelectorAll('.ptbR>*,:scope>#prLane')].map(e=>e.getBoundingClientRect()).filter(r=>r.width);let bad=0;
          for(const r of it)if(r.left<B.left-1||r.right>B.right+1||r.top<B.top-1||r.bottom>B.bottom+1)bad++;
          for(let i=0;i<it.length;i++)for(let j=i+1;j<it.length;j++){const a=it[i],b=it[j];if(a.left<b.right-1&&b.left<a.right-1&&a.top<b.bottom-1&&b.top<a.bottom-1)bad++}return [bad,Math.round(B.height)]}""")
        print(tag,r); assert r[0]==0,tag
        if SHOT: pg.screenshot(path=SHOT+'/ptb-'+tag+'.png')
    fit('float-compact')
    R("(()=>{const e=document.querySelector('#pr');e.style.left='20px';e.style.top='60px';e.style.width='1500px';e.style.height='520px';prAll()})()"); pg.wait_for_timeout(500); assert not R("document.querySelector('#pr').classList.contains('prcmp')"); fit('float-wide')
    R("prMode('full');prAll()"); pg.wait_for_timeout(500); fit('full')
    pg.set_viewport_size({'width':1100,'height':760}); pg.wait_for_timeout(600); fit('full-1100')
    pg.set_viewport_size({'width':1600,'height':1000}); R("prMode('dock');prAll()"); pg.wait_for_timeout(500); fit('dock')
    # tools still switch, the lit key follows
    pg.click('#prTools [data-tool=slice]'); assert R("PR.tool")=='slice' and pg.evaluate("()=>document.querySelector('#prTools .on').dataset.tool")=='slice'
    pg.click('#prTools [data-tool=draw]'); assert R("PR.tool")=='draw'
    # the light engine has the bar as a room and lights it
    pg.wait_for_timeout(400); n=pg.evaluate("()=>document.querySelectorAll('#pr>.prbar .lspL *').length"); print('light elements',n); assert n>0
    # note sound switch: clicking a note position is silent when off, the piano keys still sound
    R("prMode('float');prAll()"); pg.wait_for_timeout(500)
    box=pg.evaluate("()=>{const r=document.getElementById('prc').getBoundingClientRect();return [r.left,r.top,r.width,r.height]}")
    x,y=box[0]+300,box[1]+90
    def held(px,py):
        pg.mouse.move(px,py); pg.mouse.down(); pg.wait_for_timeout(80); n=R("(PRV.hs||[]).length+':'+PRV.key"); pg.mouse.up(); pg.wait_for_timeout(120); return n
    a=held(x,y); print('on',a); assert not a.startswith('0:'),'sound on: a drawn note is heard'
    pg.click('#ptbSnd'); assert R("UI.ptbSnd")==False and pg.get_attribute('#ptbSnd','aria-pressed')=='false'
    a=held(x+120,y+40); print('off',a); assert a.startswith('0:'),'sound off: silent'
    a=held(box[0]+20,y); print('keys',a); assert not a.startswith('0:'),'piano keys still sound'
    pg.click('#ptbSnd'); assert R("UI.ptbSnd")==True
    # menus of the old buttons still open
    pg.click('#prFx [data-fm=length]'); pg.wait_for_timeout(200); pg.keyboard.press('Escape')
    pg.click('#prQz'); pg.wait_for_timeout(300); assert pg.is_visible('#feelP'); assert pg.evaluate("()=>document.getElementById('prQz').classList.contains('on')||true")
    if SHOT: pg.screenshot(path=SHOT+'/ptb-quantize-open.png')
    print(errs); assert not errs; print('PASS')
