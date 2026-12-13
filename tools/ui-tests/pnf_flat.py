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
    # task PNF 3: a row of short notes and one lamp: above the middle, above-left, and left in the same row (Ilja's three pictures)
    row="Array.from({length:28},(_,i)=>({s:1+i*.125,p:50,l:.11,v:.7}))"
    for nm,lamp in [('above','{s:1.9,p:52,l:.11,v:.8,sel:true}'),('aboveleft','{s:.75,p:51,l:.11,v:.8,sel:true}'),('left','{s:.5,p:50,l:.11,v:.8,sel:true}'),('far','{s:2.5,p:58,l:.5,v:.8,sel:true},{s:2.5,p:55,l:.5,v:.8,sel:true}')]:
        R("(()=>{const c=prClip().c;c.notes="+row+".concat(["+lamp+"]);PR.ppb=230;PR.x=0;PR.rh=20;PR.y=(127-60)*PR.rh;changed(false);dirty=true})()"); pg.wait_for_timeout(250); shot('l3-'+nm)
        if nm=='left': # only the first note of the row may be lit: the others stand behind it
            lit=J("(()=>{drawPR();return prClip().c.notes.slice(0,28).map(n=>{const E=PNF.lc.get((KEYW+(n.s-PR.x)*PR.ppb)+'|'+py(n.p)+'|'+Math.max(3,n.l*PR.ppb-1));return E&&E.on?1:0})})()"); assert lit[0]==1 and sum(lit)==1,lit
        if nm=='above':
            mx=J("(()=>{drawPR();let m=0;for(const E of PNF.lc.values())m=Math.max(m,E.T,E.L,E.R,E.B);return m})()"); print('strongest highlight',round(mx,3)); assert mx<.6
    t=J("(()=>{const c=prClip().c;c.notes=[];for(let i=0;i<600;i++)c.notes.push({s:(i%60)*.125,p:40+(i*7)%24,l:.11,v:.7,sel:i%19==0});changed(false);const f=()=>{const a=performance.now();for(let i=0;i<100;i++)drawPR();return (performance.now()-a)/100};f();const warm=f();const cold=(()=>{const a=performance.now();for(let i=0;i<30;i++){PNF.ls='';drawPR()}return (performance.now()-a)/30})();UI.prvLx=false;f();const off=f();delete UI.prvLx;return [off,warm,cold]})()")
    print('600 notes, 32 lamps: drawPR ms light off %.2f, light kept %.2f, light recomputed %.2f'%tuple(t))
    print(errs); assert not errs; print('PASS')
