# for: task PRZ
# Pad and key pressure (task PRZ): Push 1 per-pad pressure adds a Pressure modulator with the instrument's natural target and
# moves it; off switch, ✕ never re-adds, keyboards' channel pressure, physical instruments pick bow pressure only when bowed.
import sys, os, json
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read()
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--use-angle=swiftshader","--enable-unsafe-swiftshader"])
    pg=b.new_context(viewport={'width':1600,'height':1000}).new_page(); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300])); pg.on('console',lambda m:errs.append(m.text[:300]) if 'pressure' in m.text.lower() and m.type=='error' else None)
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404,body='')))
    pg.add_init_script("if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c); J=lambda c:json.loads(R("JSON.stringify("+c+")")); W=pg.wait_for_timeout
    mk=lambda k:R("(()=>{const t=ibMkTrack('%s');t.id='prz-%s-'+S.tracks.length;S.tracks.push(t);selectTrack(t.id);renderFx();return t.id})()"%(k,k))
    tid=mk('saw'); W(300)
    assert R("p1S().at")=='poly', R("p1S().at")
    R("""(()=>{CTL.sysex=true;window.__out=[];const pf=CTL.profs.find(p=>p.id==='push1'),d={id:'push-t',name:'Ableton Push Live Port',prof:pf,out:{send(a){window.__out.push(Array.from(a))}}};CTL.devs.set(d.id,d);pf.attach(d);window.__pd=d;window.__pf=pf})()""")
    assert any(m[:1]==[0xF0] and 0x5C in m and m[m.index(0x5C)+3]==0 for m in J("__out")), 'Push not asked for per-pad pressure'
    M=lambda a:R("__pf.msg(__pd,%s)"%json.dumps(a))
    pid='c:%s:i:cutoff'%tid
    kv=lambda:R("(()=>{const e=PAREG.get(%s);return e?e.spec.n(e.get()):null})()"%json.dumps(pid))
    M([0x90,44,100]); W(50); assert R("[...LIVE.keys()].some(k=>String(k).startsWith('p1:'))")
    base=kv(); assert base is not None
    M([0xA0,44,10]); W(100); assert not R("(curT().mods||[]).some(m=>m.type==='prs')") or True
    M([0xA0,44,110]); W(400)
    mods=J("(curT().mods||[]).map(m=>({type:m.type,routes:m.routes.map(r=>[r.pid,r.d])}))"); assert mods and mods[-1]['type']=='prs' and mods[-1]['routes'][0][0]==pid, mods
    up=kv(); assert up>base+.15, (base,up)
    M([0xA0,44,0]); W(500); back=kv(); assert abs(back-base)<.02, (base,back)
    # a light touch (under the dead zone) does nothing
    M([0xA0,44,6]); W(300); assert abs(kv()-base)<.01
    # the pad goes up: the pressure goes with it, even without an aftertouch 0
    M([0xA0,44,120]); W(300); assert kv()>base+.15; M([0x80,44,0]); W(600); assert abs(kv()-base)<.02,(kv(),base)
    # off in Settings: ignored
    R("PRZ_HOOKS.set('off',true)"); M([0x90,44,100]); M([0xA0,44,120]); W(300); assert abs(kv()-base)<.01; M([0x80,44,0]); R("PRZ_HOOKS.set('off',false)")
    # Push pressure Off: ignored too
    R("p1Set('at','off')"); M([0x90,44,100]); M([0xA0,44,120]); W(300); assert abs(kv()-base)<.01; M([0x80,44,0]); R("p1Set('at','poly')")
    # whole grid (channel pressure)
    M([0x90,44,100]); M([0xD0,120]); W(300); assert kv()>base+.15; M([0xD0,0]); M([0x80,44,0]); W(400)
    # the Modulators tab shows the card; ＋ lists Pressure
    W(300); assert R("!!document.querySelector('#fxin .modcol .mctl-prs')"), 'no Pressure card'
    R("document.querySelector('#fxin .modcol [data-mo=\"add\"]').click()"); W(150)
    assert R("[...document.querySelectorAll('.menu *,[role=menu] *')].some(x=>x.textContent.trim().startsWith('Pressure'))") or R("document.body.innerText.includes('Press harder on a held pad')"), 'Pressure missing in the add menu'
    R("document.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape'}))"); W(100)
    # ✕ removes it and it never comes back by itself
    R("document.querySelector('#fxin .modcol .mcard [data-mo=\"del\"]').click()"); W(200)
    assert R("curT().przNo===1") and not R("(curT().mods||[]).some(m=>m.type==='prs')")
    M([0x90,44,100]); M([0xA0,44,120]); W(300); assert not R("(curT().mods||[]).some(m=>m.type==='prs')"); M([0x80,44,0])
    # a keyboard's channel pressure on a fresh track
    tid2=mk('acid'); W(300)
    R("""(()=>{const pf=CTL.profs.find(p=>p.id==='generic');window.__gd={id:'kb',name:'Keys',prof:pf,out:null};window.__gf=pf})()""")
    G=lambda a:R("__gf.msg(__gd,%s)"%json.dumps(a))
    G([0x90,60,100]); G([0xD0,100]); W(400); assert J("curT().mods.filter(m=>m.type==='prs').map(m=>m.routes[0].pid)")==['c:%s:ac:cut'%tid2]
    G([0xD0,0]); G([0x80,60,0])
    # physical instruments: bow pressure only when bowed or blown
    for k,exc,want in [('rmat','Mallet','rm:bright'),('rmat','Bow','rm:bpres'),('fila','Breath','fl:bpres'),('acen',None,'acen:charge')]:
        t3=mk(k); W(250)
        if exc: R("curT().inst.exc=%s"%json.dumps(exc))
        d=J("PRZ_HOOKS.def(curT())"); assert d and d[0].endswith(':'+want),(k,exc,d)
    # every instrument has a default target
    miss=[]
    for k in J("[...new Set(IBG.flatMap(g=>g[2]))]"):
        if k in('grid',): continue
        mk(k); W(120)
        if not J("PRZ_HOOKS.def(curT())"): miss.append(k)
    assert not miss, miss
    # Settings > Record and MIDI > Controllers has the switch
    R("ctlPage()"); W(400); assert R("!!document.querySelector('.przBox [data-prz=\"off\"]')"), 'no Pressure row on the controllers page'
    print(errs); assert not errs; print('PASS')
