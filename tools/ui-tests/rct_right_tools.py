# for: task RCT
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
    # scroll so a clip is visible: first track with clips
    R("(()=>{const t=S.tracks.findIndex(t=>t.clips&&t.clips.length&&!t.clips[0].notes&&t.clips[0].buf);const k=t<0?S.tracks.findIndex(t=>t.clips&&t.clips.length):t;const c=S.tracks[k].clips[0];V.x=Math.max(0,c.start-0.5);dirty=true;window.__k=k})()")
    pg.wait_for_timeout(600)
    info=json.loads(R("JSON.stringify((()=>{const a=arr.getBoundingClientRect(),k=window.__k,c=S.tracks[k].clips[0],g=clipGeom(k,c);return{L:a.left,T:a.top,g:[g.x||g.x0,g.y||g.y0,g.w,g.h],X0,AY,n:S.tracks[k].clips.length,len:c.len,ppb:V.ppb}})())"))
    print(info)
    L,T=info['L'],info['T']
    cx=L+info['X0']+30; cy=T+info['AY']+ 20
    # find a point that hits a clip
    hit=json.loads(R("JSON.stringify((()=>{for(let y=AY+4;y<AY+500;y+=6)for(let x=X0+10;x<X0+700;x+=10){const H=arrHit(x,y);if(H&&H.c)return[x,y]}return null})())"))
    print('hit',hit); assert hit
    hx,hy=L+hit[0],T+hit[1]
    mid=json.loads(R("JSON.stringify((()=>{const H=arrHit(%d,%d),c=H.c;return[X0+(c.start+c.len*0.4-V.x)*V.ppb,%d]})())"%(hit[0],hit[1],hit[1])))
    print('mid',mid)
    if mid[0]<2000: hx,hy=L+mid[0],T+mid[1]
    print(R("JSON.stringify((()=>{const H=arrHit(%d,%d);return[H.c.start,H.c.len,V.x+(%d-X0)/V.ppb,snapA(V.x+(%d-X0)/V.ppb,false)]})())"%(hit[0],hit[1],hit[0],hit[0])))
    def drag(tool,mods=(),btn='right',move=True):
        R("UI.lgtR=%s"%json.dumps(None if tool=='menu' else tool)); R("lgtPaint();SELR=null;SELCS.clear();selC=null;RS=null;closeMenu()")
        pg.mouse.move(hx,hy)
        for m in mods: pg.keyboard.down(m)
        pg.mouse.down(button=btn)
        if move: pg.mouse.move(hx+120,hy+60,steps=6)
        st=json.loads(R("JSON.stringify({rs:!!RS&&!RS.fake,tool:RS&&RS.tool,alt:RS&&RS.alt})"))
        pg.mouse.up(button=btn)
        for m in mods: pg.keyboard.up(m)
        pg.wait_for_timeout(250)
        after=json.loads(R("JSON.stringify({selr:!!SELR,sel:SELCS.size+(selC?1:0),menu:!ctxm.hidden,nclips:S.tracks.reduce((a,t)=>a+t.clips.length,0)})"))
        return st,after
    n0=json.loads(R("JSON.stringify(S.tracks.reduce((a,t)=>a+t.clips.length,0))"))
    # Menu: drag selects, plain click opens menu, Ctrl/Shift = range marquee
    st,a=drag('menu'); print('menu drag',st,a); assert st['rs'] and not st['alt'] and not a['menu']
    st,a=drag('menu',move=False); print('menu click',st,a); assert a['menu']
    st,a=drag('menu',('Control',)); print('menu ctrl',st,a); assert st['rs'] and st['alt'] and a['selr']
    st,a=drag('menu',('Shift',)); print('menu shift',st,a); assert st['rs'] and st['alt'] and a['selr']
    st,a=drag('marquee'); print('marquee',st,a); assert st['rs'] and st['tool'] and a['selr']
    for t in ['pencil','scissors','glue','eraser','mute','fade','pitch','warp']:
        for mv in (True,False):
            for mods in ((),('Control',),('Shift',)):
                st,a=drag(t,mods,move=mv)
                print(t,mv,mods,st,a)
                assert not st['rs'] and not a['selr'] and not a['menu'] and a['sel']==0 or t in('eraser',) , (t,st,a)
    # tools act: scissors cuts on plain click (re-open for fresh count)
    hit=json.loads(R("JSON.stringify((()=>{for(let y=AY+4;y<AY+500;y+=6)for(let x=X0+10;x<X0+700;x+=4){const H=arrHit(x,y);if(H&&H.c&&H.c.len>8){const b=V.x+(x-X0)/V.ppb;if(b>H.c.start+2&&b<H.c.start+H.c.len-2)return[x,y]}}return null})())"));assert hit; hx,hy=L+hit[0],T+hit[1]
    R("UI.lgtR='scissors';lgtPaint()"); c0=json.loads(R("JSON.stringify(S.tracks.reduce((a,t)=>a+t.clips.length,0))"))
    pg.mouse.move(hx,hy); pg.mouse.down(button='right'); pg.mouse.up(button='right'); pg.wait_for_timeout(200)
    c1=json.loads(R("JSON.stringify(S.tracks.reduce((a,t)=>a+t.clips.length,0))")); print('scissors',c0,c1); assert c1==c0+1
    R("UI.lgtR='mute';lgtPaint()"); pg.mouse.move(hx,hy); pg.mouse.down(button='right'); pg.mouse.move(hx+30,hy+5,steps=3); pg.mouse.up(button='right'); pg.wait_for_timeout(200)
    print('mute drag ok')
    R("UI.lgtR='eraser';lgtPaint()"); pg.mouse.move(hx,hy); pg.mouse.down(button='right'); pg.mouse.up(button='right'); pg.wait_for_timeout(200)
    c2=json.loads(R("JSON.stringify(S.tracks.reduce((a,t)=>a+t.clips.length,0))")); print('eraser',c1,c2); assert c2==c1-1
    # editor open: tool steps aside to Menu / Pointer, comes back after
    R("UI.lgtR='eraser';UI.lgtL='scissors'")
    assert R("lgtCur('r')")=='eraser' and R("lgtCur('l')")=='scissors'
    R("PR.open=true"); assert R("lgtCur('r')")=='menu' and R("lgtCur('l')")=='pointer', 'editor open'
    R("PR.open=false;WZ.on=true"); assert R("lgtCur('r')")=='menu'
    R("UI.lgtL='warp'"); assert R("lgtCur('l')")=='warp'
    R("WZ.on=false;UI.lgtL='scissors'"); assert R("lgtCur('r')")=='eraser' and R("lgtCur('l')")=='scissors', 'back'
    print('editor step-aside ok')
    assert not errs, errs; print('PASS')
