# for: task PQZ
# Piano roll: right-drag box selection, right-click notes menu, Quantize (Q, panel preview, one undo step).
import sys, os, json
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read(); SHOT=os.environ.get('SHOT')
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--use-angle=swiftshader","--enable-unsafe-swiftshader"])
    pg=b.new_context(viewport={'width':1600,'height':1000}).new_page(); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404,body='')))
    pg.add_init_script("if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c); J=lambda c:json.loads(R("JSON.stringify("+c+")"))
    R("openDemoFractals()"); pg.wait_for_timeout(3000)
    # a known clip: 8 notes, each a bit off the 1/16 grid
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);c.notes=[];for(let i=0;i<8;i++)c.notes.push({p:60+i,s:c.off+i*.5+.06,l:.3,v:.8});openPR(t,c)})()"); pg.wait_for_timeout(900)
    R("(()=>{PR.snap=.25;PR.ppb=90;PR.x=prClip().c.off-.5;PR.rh=14;const gh=prc.clientHeight-VELH-PRUL;PR.y=(127-64)*PR.rh-gh/2;clampPR();dirty=true})()"); pg.wait_for_timeout(300)
    g=J("(()=>{const r=prc.getBoundingClientRect(),z=ZOOM||1,c=prClip().c;return{l:r.left,t:r.top,z,off:c.off,x:PR.x,y:PR.y,ppb:PR.ppb,rh:PR.rh,KEYW,PRUL}})()")
    X=lambda beat:g['l']+(g['KEYW']+(beat-g['x'])*g['ppb'])*g['z']; Y=lambda pitch:g['t']+(g['PRUL']+(127-pitch)*g['rh']-g['y']+g['rh']/2)*g['z']
    off=g['off']; sel=lambda:J("prClip().c.notes.filter(n=>n.sel).map(n=>n.p)"); N=lambda:J("prClip().c.notes.map(n=>[n.p,Math.round(n.s*1000-prClip().c.off*1000)/1000,n.l])")
    u0=R("UNDO.length")
    # 1. right-drag over notes 60..63 selects them and deletes nothing
    pg.mouse.move(X(off-.3),Y(63.9)); pg.mouse.down(button='right'); pg.mouse.move(X(off+1.9),Y(59.6),steps=6); pg.mouse.up(button='right'); pg.wait_for_timeout(150)
    assert sel()==[60,61,62,63],sel(); assert len(N())==8; assert R("ctxm.hidden")
    # 2. Q quantizes only the selection, one undo step
    pg.keyboard.press('q'); pg.wait_for_timeout(150); n=N()
    assert [x[1] for x in n[:4]]==[0,.5,1,1.5],n; assert abs(n[4][1]-2.06)<1e-6,n; assert R("UNDO.length")==u0+1
    # 3. right-click a selected note: menu, selection kept; right-click an unselected note: it becomes the selection
    pg.mouse.click(X(off+.1),Y(60),button='right'); pg.wait_for_timeout(200)
    assert not R("ctxm.hidden"); assert sel()==[60,61,62,63]; assert 'Quantize settings' in R("ctxm.textContent") and 'Velocity' in R("ctxm.textContent")
    if SHOT: pg.screenshot(path=SHOT+'/menu.png')
    pg.keyboard.press('Escape'); pg.wait_for_timeout(150)
    pg.mouse.click(X(off+3.1),Y(66),button='right'); pg.wait_for_timeout(200); assert sel()==[66],sel(); assert len(N())==8
    # a chip quantizes that note to 1/8
    pg.click("#ctxm .mchips button:has-text('1/8')"); pg.wait_for_timeout(150); assert N()[6][1]==3.0,N()
    # 4. panel: preview without an undo step, Undo preview restores, Quantize = one step; 50% strength moves halfway
    R("prClip().c.notes.forEach(n=>n.sel=false)"); u1=R("UNDO.length"); pg.keyboard.press('Shift+Q'); pg.wait_for_timeout(250)
    assert R("!!document.querySelector('#feelP [data-pq=str]')") and R("$('#prQz').classList.contains('on')")
    pg.eval_on_selector("#feelP [data-pq=str]","e=>{e.value=50;e.dispatchEvent(new Event('input',{bubbles:true}))}"); pg.wait_for_timeout(100)
    assert abs(N()[4][1]-2.03)<1e-6,N(); assert R("UNDO.length")==u1
    if SHOT: pg.screenshot(path=SHOT+'/panel.png')
    pg.click("#feelP [data-pq=cancel]"); pg.wait_for_timeout(100); assert abs(N()[4][1]-2.06)<1e-6
    pg.click("#feelP [data-pq=go]"); pg.wait_for_timeout(100); assert abs(N()[4][1]-2.03)<1e-6; assert R("UNDO.length")==u1+1
    R("undo()"); pg.wait_for_timeout(200); assert abs(N()[4][1]-2.06)<1e-6
    # 5. swing 66%: the off 1/16 at .25 goes to .33
    assert abs(R("pqzNear(.27,.25,66)")-.33)<1e-9 and R("pqzNear(.52,.25,66)")==.5
    # 6. closing the panel with a preview running puts the notes back
    pg.eval_on_selector("#feelP [data-pq=str]","e=>{e.value=100;e.dispatchEvent(new Event('input',{bubbles:true}))}"); assert N()[4][1]==2.0
    pg.click("#prQz"); pg.wait_for_timeout(150); assert R("!document.querySelector('#feelP')"); assert abs(N()[4][1]-2.06)<1e-6
    print(errs); assert not errs; print('PASS')
