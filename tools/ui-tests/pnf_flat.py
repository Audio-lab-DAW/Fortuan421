# for: task PNF
# Piano roll flat look: tint notes, quiet dot, automatic grid (lanes with a scale, keys without, bands for drums), edge-highlight light, off switch.
import sys, os, json
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read(); SHOT=os.environ.get('SHOT')
PH=[[3,88,1,.8,1],[4,88,1,.85,1],[6.6,87,.4,.6,1],[7,87,.6,.8,1],[0,83,.3,.7,0],[6,81,.6,.75,1],[.3,80,1,.7,0],[1.3,80,.7,.6,0],[4,78,.6,.7,1],[3.65,77,.35,.5,1],[4,77,1,.85,1],[.6,72,2,.7,0],[6.9,72,1,.8,1],[5,70,.6,.75,1],[7.2,84,.8,.7,0],[5.2,84,.6,.3,0],[2.2,86,.7,.9,0]]
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--use-angle=swiftshader","--enable-unsafe-swiftshader","--autoplay-policy=no-user-gesture-required"])
    pg=b.new_context(viewport={'width':1600,'height':1000},device_scale_factor=2).new_page(); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404,body='')))
    pg.add_init_script("if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c); J=lambda c:json.loads(R("JSON.stringify("+c+")"))
    R("openDemoFractals()"); pg.wait_for_timeout(3000)
    notes=[{'s':a,'p':q-24,'l':l,'v':v,'sel':bool(s)} for a,q,l,v,s in PH]; notes[11]['m']=True
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.inst&&t.inst.preset!=='drums'&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);c.off=0;c.len=Math.max(c.len,8);c.notes="+json.dumps(notes)+";openPR(t,c)})()")
    pg.wait_for_timeout(500)
    view="PR.ppb=150;PR.x=0;PR.rh=20;PR.y=Math.max(0,(127-66)*PR.rh);dirty=true"
    sc=R("Object.keys(SCALES).find(k=>/harm/i.test(k))||Object.keys(SCALES).find(k=>SCALES[k])"); print('scale',sc)
    R("PR.scale="+json.dumps(sc)+";PR.root=7;"+view); pg.wait_for_timeout(400)
    def shot(n):
        if SHOT: pg.locator('#prc').screenshot(path=SHOT+'/pnf-'+n+'.png')
    assert R("pnfOn()")==True and R("pnfGridMode(dsP1Begin(prClip().t,prClip().c),SCALES[PR.scale])")=='lanes'; shot('lanes-light')
    R("prClip().c.notes.forEach(n=>n.sel=false);dirty=true"); pg.wait_for_timeout(200); shot('lanes-plain')
    R("prClip().c.notes.forEach((n,i)=>n.sel=i<2||i==9||i==10);PR.scale=Object.keys(SCALES).find(k=>!SCALES[k]);dirty=true"); pg.wait_for_timeout(200)
    assert R("pnfGridMode(dsP1Begin(prClip().t,prClip().c),SCALES[PR.scale])")=='keys'; shot('keys')
    R("UI.pnfGrid='bands';dirty=true"); pg.wait_for_timeout(200); shot('bands'); R("delete UI.pnfGrid")
    assert R("pnfGridMode({drum:true},[0])")=='bands'
    # cost of one whole piano roll redraw, new look against the old one, same notes and selection
    R("PR.scale="+json.dumps(sc)+";dirty=true")
    t=J("(()=>{const f=()=>{const a=performance.now();for(let i=0;i<300;i++)drawPR();return (performance.now()-a)/300};UI.pnfX=false;f();const o=f();delete UI.pnfX;f();const n=f();return [o,n]})()")
    print('drawPR ms old %.3f new %.3f'%(t[0],t[1]))
    R("UI.pnfX=false;dirty=true"); pg.wait_for_timeout(200); shot('old'); R("delete UI.pnfX;dirty=true")
    print(errs); assert not errs; print('PASS')
