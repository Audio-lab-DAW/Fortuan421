# for: task PRV
# Piano roll: quiet quantize ghost under the notes, velocity view menu (lane + notes), wave ghost render.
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
    pg.add_init_script("if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c); J=lambda c:json.loads(R("JSON.stringify("+c+")"))
    R("openDemoFractals()"); pg.wait_for_timeout(3000)
    notes=[{'p':60+(i*3)%12,'s':i*.5+[.12,-.09,.06,.14,-.1,.05,.11,-.07][i],'l':.4,'v':.3+.09*i} for i in range(8)]
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.inst&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);c.off=0;c.len=Math.max(c.len,4);S.bpm=120;c.notes="+json.dumps(notes)+";openPR(t,c);PR.snap=.25;PR.ppb=220;PR.x=0;PR.y=Math.max(0,(127-72)*PR.rh);Object.assign(PQZ.o,{g:0,mod:'s',str:50,sw:50,st:true,en:false,ln:false,rg:0,ob:0,ch:false,pk:0})})()")
    pg.wait_for_timeout(500)
    R("prClip().c.notes[2].sel=true;prClip().c.notes[3].sel=true;focusArea='pr';pqzOpen();PR.ppb=170;PR.x=0;PR.rh=18;PR.y=Math.max(0,(127-74)*PR.rh);dirty=true"); pg.wait_for_timeout(300); R("pqzPreview()"); pg.wait_for_timeout(300)
    assert R("PQZ.vis")==True; assert R("!!document.getElementById('prvSel')")
    if SHOT: pg.screenshot(path=SHOT+'/prv-quantize.png')
    R("pqzRestore();pqzOpen()"); pg.wait_for_timeout(200)
    # the menu: lane looks and note looks, saved in UI
    for v in ['lines','stems','heat','tabs']:
        pg.select_option('#prvSel','v:'+v); pg.wait_for_timeout(120); assert R("UI.prvV")==v
        if SHOT: pg.screenshot(path=SHOT+'/prv-lane-'+v+'.png')
    for v in ['bright','level','heat']:
        pg.select_option('#prvSel','n:'+v); pg.wait_for_timeout(120); assert R("UI.prvN")==v; assert R("document.getElementById('prvSel').value")=='v:tabs'
        if SHOT: pg.screenshot(path=SHOT+'/prv-notes-'+v+'.png')
    pg.select_option('#prvSel','n:plain')
    # wave ghost: one render after rest, peaks kept
    pg.click('#prvWvB'); pg.click('#prvWvP [data-prvw=behind]'); assert pg.is_visible('#prvWvP [data-prvwa]'); pg.wait_for_function("()=>AudioLab.run('PRVW.cur')",timeout=30000)
    print('peaks',R("PRVW.pk.length"),R("Math.max(...PRVW.pk).toFixed(2)"))
    if SHOT: pg.screenshot(path=SHOT+'/prv-wave-behind.png')
    k=R("PRVW.key"); R("dirty=true"); pg.wait_for_timeout(800); assert R("PRVW.key")==k  # no re-render without a change
    pg.fill('#prvWvP [data-prvwa]','30'); assert abs(R("UI.prvWa")-.3)<1e-6
    if SHOT: pg.screenshot(path=SHOT+'/prv-wave-behind30.png')
    pg.click('#prvWvP [data-prvw=each]'); pg.wait_for_timeout(300); assert R("UI.prvW")=='each'
    if SHOT: pg.screenshot(path=SHOT+'/prv-wave-each.png')
    pg.click('#prvWvP [data-prvw=in]'); pg.wait_for_timeout(300); assert not pg.is_visible('#prvWvP [data-prvwa]')
    pg.mouse.click(900,80); pg.wait_for_timeout(150); assert not pg.is_visible('#prvWvP')
    R("PR.rh=22;PR.y=(127-72)*22;dirty=true"); pg.wait_for_timeout(300)
    if SHOT: pg.screenshot(path=SHOT+'/prv-wave-in.png')
    # task PRV 6: close notes, one selected: the light is visible
    R("(()=>{const c=prClip().c;c.notes=[{p:62,s:1,l:.5,v:.7,sel:true},{p:63,s:1.55,l:.4,v:.5},{p:61,s:1.1,l:.3,v:.6},{p:62,s:2.3,l:.5,v:.8},{p:62,s:.3,l:.5,v:.4}];PR.y=(127-66)*PR.rh;dirty=true})()"); pg.wait_for_timeout(300)
    if SHOT: pg.screenshot(path=SHOT+'/prv-light.png')
    # task PRV 7: clicking a velocity selects its note
    R("prClip().c.notes.forEach(n=>n.sel=false);dirty=true"); pg.wait_for_timeout(150)
    bx=J("(()=>{const r=prc.getBoundingClientRect(),n=prClip().c.notes[3];return [r.left+(KEYW+(n.s-PR.x)*PR.ppb+8)*ZOOM,r.top+(prc.clientHeight-8)*ZOOM]})()")
    pg.mouse.click(bx[0],bx[1]); pg.wait_for_timeout(150); assert J("prClip().c.notes.map(n=>!!n.sel)")==[False,False,False,True,False],J("prClip().c.notes.map(n=>!!n.sel)")
    # task PRV 2: the arrow hides the lane, the floating Velocity button brings it back
    pg.click('#prvHideB'); pg.wait_for_timeout(200); assert R("UI.prvHide")==True and R("VELH")==0 and pg.is_visible('#prvShowB') and not pg.is_visible('#prvSel')
    if SHOT: pg.screenshot(path=SHOT+'/prv-hidden.png')
    pg.click('#prvShowB'); pg.wait_for_timeout(200); assert R("!UI.prvHide")==True and R("VELH")>=32 and pg.is_visible('#prvHideB') and not pg.is_visible('#prvShowB')
    if SHOT: pg.screenshot(path=SHOT+'/prv-shown.png')
    print(errs); assert not errs; print('PASS')
