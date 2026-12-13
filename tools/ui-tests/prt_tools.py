# for: task PRT
# Piano roll: Slice cuts in the middle of each crossing (slanted, flat, click, tiny notes, grid mode), right-click menus per tool.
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
    # notes: a long one, a tiny one (1/64), one on the next row
    notes=[{'p':60,'s':0,'l':2,'v':.8},{'p':62,'s':1,'l':1/64,'v':.8},{'p':64,'s':0,'l':2,'v':.8}]
    def setup():
        R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.inst&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);c.off=0;c.len=Math.max(c.len,4);c.notes="+json.dumps(notes)+";openPR(t,c);setPRTool('slice')})()")
        pg.wait_for_timeout(400); R("PR.snap=.25;PR.ppb=200;PR.x=0;PR.rh=16;PR.y=(127-70)*16;dirty=true"); pg.wait_for_timeout(100)
    X=lambda beat:R("KEYW+(%r-PR.x)*PR.ppb"%beat); Y=lambda pitch:R("py(%d)+PR.rh/2"%pitch)
    def cut(x0,y0,x1,y1,alt=False): return J("(()=>{const c=prClip().c;return sliceNotes(c,%r,%r,%r,%r,%s)})()"%(x0,y0,x1,y1,'false' if alt else 'true'))
    def starts(pitch): return sorted(round(n['s'],4) for n in J("prClip().c.notes") if n['p']==pitch)
    setup()
    # slanted line from (beat .5, row 64 top) to (beat 1.5, row 60 bottom): each note cut where the line passes its row's middle
    top64=R("py(64)");bot60=R("py(60)+PR.rh");x0=X(.5);x1=X(1.5)
    n=cut(x0,top64,x1,bot60); print('slanted cuts',n,starts(64),starts(60),starts(62))
    s64=starts(64)[1];s60=starts(60)[1]
    e64=.5+(1.5-.5)*((Y(64)-top64)/(bot60-top64));e60=.5+(1.5-.5)*((Y(60)-top64)/(bot60-top64))
    assert abs(s64-e64)<.01 and abs(s60-e60)<.01,(s64,e64,s60,e60)
    assert len(starts(62))==2  # the tiny note was crossed: cut too
    setup()
    # a click on the long note cuts right there (precise, off grid)
    assert cut(X(.37),Y(60),X(.37),Y(60))==1 and abs(starts(60)[1]-.37)<.01
    setup()
    # tiny note: a vertical line 3 px to the side still cuts it, inside
    tx=X(1)+R("1/64*PR.ppb")+3
    assert cut(tx,Y(62)-20,tx,Y(62)+20)>=1; s=starts(62); assert len(s)==2 and 1<s[1]<1+1/64,s
    setup()
    # grid mode: Alt flips to grid, cut lands on the nearest 1/4-beat line
    cut(X(.37),Y(60),X(.37),Y(60),alt=True); assert abs(starts(60)[1]-.25)<1e-6,starts(60)
    R("prtSet('slice','m','g');prtSet('slice','g',.5)"); setup()
    cut(X(.8),Y(60),X(.8),Y(60)); assert abs(starts(60)[1]-1)<1e-6,starts(60)
    R("prtSet('slice','m','p')")
    # right-click menus on every tool button
    tools=J("[...document.querySelectorAll('#prTools [data-tool]')].map(b=>b.dataset.tool)")
    for tl in tools:
        pg.click('#prTools [data-tool=%s]'%tl,button='right'); pg.wait_for_timeout(120)
        assert pg.is_visible('#ctxm') and R("PR.tool")==tl, tl
        print(tl, J("[...document.querySelectorAll('#ctxm .mh, #ctxm button')].slice(0,4).map(b=>b.textContent.trim().slice(0,30))"))
        if SHOT: pg.screenshot(path=SHOT+'/prt-menu-'+tl+'.png',clip={'x':0,'y':0,'width':1600,'height':700})
        pg.keyboard.press('Escape'); pg.wait_for_timeout(80)
    # a pick from the menu is saved
    pg.click('#prTools [data-tool=slice]',button='right'); pg.wait_for_timeout(100)
    pg.click('#ctxm button:has-text("Cut to grid")'); assert R("UI.prtm.slice.m")=='g'
    R("prtSet('slice','m','p')")
    # drag preview screenshot
    setup()
    if SHOT:
        R("pd={k:'slice',x0:%r,y0:%r,x1:%r,y1:%r,alt:false};dirty=true"%(x0,top64-10,x1,bot60+10)); pg.wait_for_timeout(200)
        pg.screenshot(path=SHOT+'/prt-slice-drag.png',clip={'x':0,'y':0,'width':1600,'height':800}); R("pd=null")
    # Erase: only one row; Mute: mute only
    R("prtSet('delete','m','row')"); r=J("(()=>{const c=prClip().c,P={p0:60};return c.notes.map(n=>prtEraseOk(n,P))})()"); assert r==[True,False,False],r
    R("prtSet('delete','m','any');prtSet('mute','m','on')"); R("(()=>{const c=prClip().c,P={done:new Set()};c.notes[0].m=true;prtMute(c,c.notes[0],P);prtMute(c,c.notes[2],P)})()")
    assert J("prClip().c.notes.map(n=>!!n.m)")==[True,False,True]; R("prtSet('mute','m','tog')")
    # task PRT 2: right-click a single note deletes it; on a multi-selection it opens the notes menu
    setup(); R("setPRTool('draw')"); pg.wait_for_timeout(100)
    def at(beat,pitch):
        r=J("(()=>{const b=prc.getBoundingClientRect(),z=ZOOM;return[b.left,b.top,z]})()"); return r[0]+X(beat)*r[2], r[1]+Y(pitch)*r[2]
    x,y=at(1.5,60); pg.mouse.click(x,y,button='right'); pg.wait_for_timeout(150)
    assert len(starts(60))==0 and not pg.is_visible('#ctxm'), starts(60)
    setup(); R("setPRTool('draw');prClip().c.notes[0].sel=true;prClip().c.notes[2].sel=true;dirty=true"); pg.wait_for_timeout(100)
    x,y=at(1.5,60); pg.mouse.click(x,y,button='right'); pg.wait_for_timeout(150)
    assert len(starts(60))==1 and pg.is_visible('#ctxm'); pg.keyboard.press('Escape')
    # task PRT 3: Shift / Cmd-Ctrl click adds and removes, Alt-drag copies, Shift box adds
    setup(); R("setPRTool('draw')"); pg.wait_for_timeout(100)
    sel=lambda:J("prClip().c.notes.map(n=>!!n.sel)")
    R("prClip().c.notes.forEach(n=>n.sel=false)")
    x,y=at(.5,60); pg.mouse.click(x,y); assert sel()==[True,False,False],sel()
    x2,y2=at(.5,64); pg.keyboard.down('Shift'); pg.mouse.click(x2,y2); pg.keyboard.up('Shift'); assert sel()==[True,False,True],sel()
    pg.keyboard.down('Control'); pg.mouse.click(x,y); pg.keyboard.up('Control'); assert sel()==[False,False,True],sel()
    pg.keyboard.down('Meta'); pg.mouse.click(x,y); pg.keyboard.up('Meta'); assert sel()==[True,False,True],sel()
    assert starts(60)==[0] and starts(64)==[0]  # modifier clicks did not move anything
    pg.keyboard.down('Alt'); pg.mouse.move(x,y); pg.mouse.down(); pg.mouse.move(x+R("PR.ppb")*2.1,y,steps=5); pg.mouse.up(); pg.keyboard.up('Alt')
    assert len(J("prClip().c.notes"))==5 and starts(60)==[0,2] and starts(64)==[0,2],(starts(60),starts(64))
    R("setPRTool('select');prClip().c.notes.forEach(n=>n.sel=false);prClip().c.notes[1].sel=true;dirty=true")
    bx,by=at(0.1,61); ex,ey=at(.3,59); pg.keyboard.down('Shift'); pg.mouse.move(bx,by); pg.mouse.down(); pg.mouse.move(ex,ey,steps=4); pg.mouse.up(); pg.keyboard.up('Shift')
    assert sel()[1]==True and sel()[0]==True,sel()
    print(errs); assert not errs; print('PASS')
