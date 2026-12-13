# for: task PQZ 4
# Piano roll Quantize round 3: pocket slider, strums, tuplets, pocket view, nudge keys, quantize while recording.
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
        R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);c.off=0;S.bpm=120;c.notes="+json.dumps([{'p':60+i,'s':s,'l':.3,'v':.8} for i,s in enumerate(starts)])+";openPR(t,c);PR.snap=.25;Object.assign(PQZ.o,{g:0,mod:'s',str:100,sw:50,st:true,en:false,ln:false,rg:0,ob:0,ch:false,kf:0})})()")
    N=lambda:[round(x,4) for x in J("prClip().c.notes.map(n=>n.s)")]
    # pocket slider 50%: average offset .04, half of it stays
    setup([.03,.54,1.05,1.54]); R("PQZ.o.kf=50;pqzApply()"); assert N()==[.02,.52,1.02,1.52],N()
    # strums are counted
    setup([1.02,1.04,1.06,2.0]); R("PQZ.o.ch=true;pqzApply()"); assert R("PQZ.strums")==1 and N()==[1,1.02,1.04,2],N()
    # quintuplets of 1/4: grid .8
    setup([.75,1.7]); R("PQZ.o.g=1;PQZ.o.mod='5';pqzApply()"); assert N()==[.8,1.6],N(); assert R("pqzName()")=='1/4 quintuplet'
    # pocket view: plan drawn while the Quantize tab is open, notes not moved
    setup([.06,.56,1.0]); R("focusArea='pr';pqzOpen()"); pg.wait_for_timeout(400)
    assert R("PQZ.vis")==True and R("PQZ.vp.length")==3 and N()==[.06,.56,1.0]; assert R("!!document.querySelector('#feelP [data-qzg]')")
    if SHOT: pg.screenshot(path=SHOT+'/panel4.png')
    pg.select_option('#feelP select[data-qzg]','0.5'); pg.wait_for_timeout(100); pg.select_option('#feelP select[data-qzm]','t'); pg.wait_for_timeout(150)  # task QLT: grid and type are drop-downs; assert R("pqzName()")=='1/8 triplet'
    pg.click("#feelP [data-pq=cancel]"); R("pqzOpen()"); pg.wait_for_timeout(200); assert R("PQZ.vis")==False
    # nudge keys
    setup([.5,1.1]); R("focusArea='pr';prClip().c.notes[0].sel=true"); L=lambda:[round(x,4) for x in J("prClip().c.notes.map(n=>n.l)")]
    pg.keyboard.press('ArrowRight'); assert N()==[.75,1.1],N()
    pg.keyboard.press('Alt+ArrowRight'); assert N()==[.76,1.1],N()
    pg.keyboard.press('Control+ArrowLeft'); assert N()==[.75,1.1],N()
    pg.keyboard.press('Control+ArrowLeft'); assert N()==[.5,1.1],N()
    pg.keyboard.press('Shift+ArrowRight'); assert L()==[.55,.3],L()
    # quantize while recording
    r=pg.evaluate("""async()=>{return await AudioLab.run(`(async()=>{const t=S.tracks.find(t=>t.id===PR.tid);Object.assign(PQZ.o,{g:0,mod:'s',str:100,rec:true});const before=t.clips.length;REC.on=true;REC.notes=new Map([[t.id,[{p:60,s:400.06,l:.5,v:.8},{p:62,s:400.57,l:.5,v:.8}]]]);REC.audio=[];await recStop();const c=t.clips[t.clips.length-1];return JSON.stringify({n:t.clips.length-before,s:c.notes.map(n=>n.s),qo:c.notes.map(n=>!!n.qo)})})()`)}""")
    r=json.loads(r); print(r); assert r['n']==1 and [round(x,3) for x in r['s']]==[0,.5] and r['qo']==[True,True],r
    print(errs); assert not errs; print('PASS')
