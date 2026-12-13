# for: task PQZ 3
# Piano roll Quantize, groove pack: quantize to a groove, to another track, straight or triplet by itself.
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
    def setup(starts):
        R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);c.off=0;S.bpm=120;c.notes="+json.dumps([{'p':60+i,'s':s,'l':.3,'v':.8} for i,s in enumerate(starts)])+";openPR(t,c);PR.snap=.25;Object.assign(PQZ.o,{g:0,mod:'s',str:100,sw:50,st:true,en:false,ln:false,rg:0,ob:0,ch:false,pk:false})})()")
    N=lambda:[round(x,4) for x in J("prClip().c.notes.map(n=>n.s)")]
    Z="Object.assign(PQZ.o,{src:'grid',au:false,gv:1,tk:''});"
    # groove: 'Swing 8 . 66%' moves the off 1/8 (step 2 of 4) by .16*4 sixteenths = .16 beat
    setup([.02,.55,1.01]); R(Z+"PQZ.o.src='groove';PQZ.o.gv=feelGrooves().findIndex(g=>g[0].startsWith('Swing 8 · 66'));pqzApply()"); assert N()==[0,.66,1],N()
    # track: another track with notes at .1 and .6 (clip at the same start); a start with no hit near falls back to the grid
    setup([.07,.63,1.27]); R(Z+"(()=>{const me=S.tracks.find(t=>t.id===PR.tid),c=prClip().c,o=S.tracks.find(t=>t.kind==='inst'&&t.id!==PR.tid&&t.clips.some(c=>c.notes));o.clips=[{...o.clips.find(c=>c.notes),start:c.start,off:0,len:4,notes:[{p:36,s:.1,l:.1,v:1},{p:36,s:.6,l:.1,v:1}]}];PQZ.o.src='track';PQZ.o.tk=o.id;pqzApply()})()"); assert N()==[.1,.6,1.25],N()
    # straight or triplet by itself: beat 0 played as triplets, beat 1 straight
    setup([.01,.34,.66,1.01,1.26,1.49]); R(Z+"PQZ.o.au=true;pqzApply()"); n=N(); assert n==[0,round(1/3,4),round(2/3,4),1,1.25,1.5],n
    # panel shows the source row and the track list
    R(Z+"PQZ.o.src='track'"); R('pqzOpen()'); pg.wait_for_timeout(200); assert R("!!document.querySelector('#feelP select[data-pq=tk]')")
    if SHOT: pg.screenshot(path=SHOT+'/panel3.png')
    print(errs); assert not errs; print('PASS')

