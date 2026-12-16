# for: task QLT
# Piano roll light trim (Ilja, 13 Dec): Snap/grid and groove pool are drop-downs, only "Quantize while recording" is a lamp, chord buttons
# and the groove list get no light, a chord button never leaves its chord sounding, the top bar light stays inside the window.
import sys, os
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read(); SHOT=os.environ.get('SHOT'); BEFORE=os.environ.get('BEFORE')
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--use-angle=swiftshader","--enable-unsafe-swiftshader","--autoplay-policy=no-user-gesture-required"])
    pg=b.new_context(viewport={'width':1600,'height':1000},device_scale_factor=2 if SHOT else 1).new_page(); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404,body='')))
    pg.add_init_script("window.LSP_DPR=1;if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c)
    R("openDemoFractals()"); pg.wait_for_timeout(3000)
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.inst&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);S.bpm=120;c.off=0;c.notes=Array.from({length:40},(_,i)=>({p:60+(i*5)%12,s:Math.max(0,i*.25+Math.sin(i*7.3)*.07+.02),l:.2,v:.8}));openPR(t,c);PR.snap=.25;PR.scale='major';PR.root=0;PQZ.o.rec=true;prMode('float');const e=document.getElementById('pr');e.style.left='60px';e.style.top='120px';e.style.width='1300px';e.style.height='640px';prAll();const z=document.getElementById('toast');if(z)z.style.display='none'})()"); pg.wait_for_timeout(800)
    def shot(n):
        if SHOT: pg.wait_for_timeout(700); pg.screenshot(path=SHOT+'/'+n+'.png',clip={'x':40,'y':60,'width':1340,'height':720})
    R("pqzOpen()"); pg.wait_for_timeout(600); shot('quantize')
    lamps=lambda: pg.evaluate("()=>{const P=document.getElementById('feelP');return P?P.querySelectorAll('.lspL > *, .lspL i').length:0}")
    if not BEFORE:
        # Snap and the grid type are drop-downs; picking one sets the grid
        assert pg.evaluate("()=>!document.querySelector('#feelP [data-pqg]')"), 'no grid keys'
        pg.select_option('#feelP select[data-qzg]','0.5'); assert R("PQZ.o.g")==0.5
        pg.select_option('#feelP select[data-qzm]','t'); assert R("PQZ.o.mod")=='t'
        pg.select_option('#feelP select[data-qzg]','0'); assert R("PQZ.o.g")==0
        assert 'Keep strum' in pg.inner_text('#feelP')
        # live selection (Ilja 08:17): the preview and the counts follow a new selection at once; task QLV: quantize is live, the first notes keep theirs
        R("(()=>{pqzRestore();const ns=prClip().c.notes;window._q0=ns.map(n=>n.s);ns.forEach((n,i)=>n.sel=i<10)})()"); pg.keyboard.press('Shift'); pg.wait_for_timeout(150)
        assert '10 selected' in pg.inner_text('#feelP .qzwSt'), pg.inner_text('#feelP .qzwSt')
        pg.select_option('#feelP select[data-qzg]','0.25'); pg.wait_for_timeout(150)
        mv=lambda a,b: R("(()=>{const ns=prClip().c.notes;let k=0;for(let i=%d;i<%d;i++)if(Math.abs(ns[i].s-_q0[i])>1e-6)k++;return k})()"%(a,b))
        print('first', mv(0,10), mv(20,30), R('PQZ.o.g'), R('!!PQZ.pv'), R('PQZ.pv?PQZ.pv.m.size:0')); assert mv(0,10)>0 and mv(20,30)==0, 'preview on the first selection'
        R("prClip().c.notes.forEach((n,i)=>n.sel=i>=20&&i<30)"); sc=pg.evaluate("()=>QZW_HOOKS.info().sel")
        bx=pg.evaluate("()=>{const r=document.getElementById('prc').getBoundingClientRect();return [r.left,r.top]}"); pg.mouse.move(bx[0]+5,bx[1]+5); pg.mouse.down(button='right'); pg.mouse.up(button='right'); pg.keyboard.press('Escape'); pg.wait_for_timeout(200)
        R("prClip().c.notes.forEach((n,i)=>n.sel=i>=20&&i<30)"); pg.keyboard.press('Shift'); pg.wait_for_timeout(200)
        print('live selection', mv(0,10), mv(20,30), pg.inner_text('#feelP .qzwSt')); assert mv(0,10)>0 and mv(20,30)>0 and '10 selected' in pg.inner_text('#feelP .qzwSt') and pg.evaluate("()=>QZW_HOOKS.info().sel")>sc
        R("pqzRestore();prClip().c.notes.forEach(n=>n.sel=false)"); pg.keyboard.press('Shift'); pg.wait_for_timeout(100); assert '40 notes' in pg.inner_text('#feelP .qzwSt')
        # the only lamp in the window is the record switch
        lit=pg.evaluate("()=>{const P=document.getElementById('feelP');return [...P.querySelectorAll('button')].filter(b=>b.matches(QZW_HOOKS.info().lit)).length}"); assert lit==2,lit
        pg.wait_for_timeout(700); n=pg.evaluate("()=>{const L=document.querySelector('#feelP>.lspL');return L?[...L.querySelectorAll('*')].filter(e=>!e.className.startsWith('lspF')&&e.getBoundingClientRect().width>0).length:0}"); print('quantize lights',n); assert n>0, 'the record switch shines'
        # one pop-over at a time
        R("ftnOpen()"); pg.wait_for_timeout(100); assert not pg.query_selector('#feelP'), 'Chance closed the Feel window'
        R("ftxOpen()"); assert R("FTX.open") and not R("FTN.open"); R("ftgOpen()"); assert R("FTG.open") and not R("FTX.open")
        R("pqzOpen()"); pg.wait_for_timeout(200); assert pg.query_selector('#feelP') and not R("FTG.open")
        # soft lamps in the top bar: tools, Quantize while recording is on
        assert pg.evaluate("()=>document.getElementById('prQz').classList.contains('qltRec')") and pg.evaluate("()=>document.querySelector('#prTools>button').dataset.lspPow")=='.55'
    pg.click('#feelP [data-ft=groove]'); pg.wait_for_timeout(500); shot('groove')
    if not BEFORE:
        assert pg.evaluate("()=>!document.querySelector('#feelP [data-fg]')"), 'groove list is a drop-down'
        pg.select_option('#feelP select[data-qzgp]','4'); assert R("FEEL.g")==4
        R("feelCancel()")
    pg.click('#feelP [data-ft=chords]'); pg.wait_for_timeout(500); shot('chords')
    # the stuck chord: press and let go of a chord button, nothing may keep sounding
    btn=pg.locator('#feelP [data-fc="0"]'); bb=btn.bounding_box(); n0=R("prClip().c.notes.length")
    pg.mouse.move(bb['x']+bb['width']/2,bb['y']+bb['height']/2); pg.mouse.down(); pg.wait_for_timeout(120); held=R("PRV.hs.length")
    pg.mouse.up(); pg.wait_for_timeout(200); after=R("PRV.hs.length"); added=R("prClip().c.notes.length")-n0
    print('held',held,'after release',after,'added',added); assert held>0 and after==0 and added>=3, 'chord released on pointer up'
    if not BEFORE:
        assert added==3, 'one chord per click'
        pg.mouse.move(bb['x']+bb['width']/2,bb['y']+bb['height']/2); pg.mouse.down(); pg.wait_for_timeout(80); pg.mouse.move(bb['x']-200,bb['y']+300); pg.wait_for_timeout(150); assert R("PRV.hs.length")==0,'released on leave'; pg.mouse.up()
        btn.focus(); pg.keyboard.down('Enter'); pg.wait_for_timeout(60); pg.keyboard.up('Enter'); pg.wait_for_timeout(150); assert R("PRV.hs.length")==0,'keyboard chord released'
        pg.mouse.move(bb['x']+bb['width']/2,bb['y']+bb['height']/2); pg.mouse.down(); pg.wait_for_timeout(80); pg.evaluate("()=>window.dispatchEvent(new Event('blur'))"); pg.wait_for_timeout(100); assert R("PRV.hs.length")==0,'released on blur'; pg.mouse.up()
        # chord, chord type and inversion keys get no light at all
        n=pg.evaluate("""()=>{const L=document.querySelector('#feelP>.lspL');return L?[...L.querySelectorAll('*')].filter(e=>e.getBoundingClientRect().width>0).map(e=>e.className+':'+e.style.cssText.slice(0,90)):[]}"""); n=[x for x in n if not x.startswith('lspF')]; print('chord tab light elements',n); assert not n
        # the top bar's light layer is clipped to the bar
        cl=pg.evaluate("()=>{const L=document.querySelector('#pr>.prbar>.lspL');if(!L)return 'none';const c=getComputedStyle(L);return c.overflow+' '+c.width}"); print('bar layer',cl); assert cl.startswith('hidden')
    R("feelOpen()"); pg.wait_for_timeout(300); R("pqzOpen()"); pg.wait_for_timeout(300); R("feelOpen()"); pg.wait_for_timeout(500); shot('bar')
    print(errs); assert not errs; print('PASS')
