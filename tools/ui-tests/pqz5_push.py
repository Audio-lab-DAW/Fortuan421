# for: task PQZ 5
# Push 1 Quantize button: press = page on/off (task PQZ 6), knobs and the buttons under the screen; the live dial.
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
    # a fake Push 1
    R("""(()=>{CTL.sysex=true;const pf=CTL.profs.find(p=>p.id==='push1'),d={id:'push-t',name:'Ableton Push Live Port',prof:pf,out:{send(a){}}};CTL.devs.set(d.id,d);pf.attach(d);window.__pd=d;window.__pf=pf})()""")
    M=lambda a:R("__pf.msg(__pd,%s)"%json.dumps(a)); scr=lambda:J("__pd.p1.disp"); Q=R("P1B.CC.quant"); ENC=J("P1.ENC")
    ENCN=lambda i,v:M([0xB0,ENC[i],v]); TAPQ=lambda:R('(__pf.msg(__pd,[0xB0,%d,127]),__pf.msg(__pd,[0xB0,%d,0]))'%(Q,Q));  # press and release in one go: a slow round trip would read as a hold (task PHM)
    R1=R("P1B.ROW1")
    # press = the page comes on (nothing quantized yet), the first button under the screen quantizes
    setup([.06,.56]); pg.wait_for_timeout(300); TAPQ(); a=scr(); assert N()==[.06,.56],N(); assert 'Live' in a[0] and 'Strength' in a[0] and 'Quantize now' in a[3],a
    M([0xB0,R1,127]); M([0xB0,R1,0]); assert N()==[0,.5],N()
    # buttons 3/4: back to the played timing
    M([0xB0,R1+2,127]); M([0xB0,R1+2,0]); assert N()==[.06,.56],N()
    # knob 3 = strength, stays on the page; a second Quantize press turns the page off
    [ENCN(2,127) for _ in range(50)]; assert R("PQZ.o.str")==50; assert '50%' in scr()[1]; TAPQ(); assert 'Strength' not in scr()[0]
    # page again: knob 2 steps the grid, buttons 7/8 switch record quantize
    R("PQZ.o.str=100"); TAPQ(); [ENCN(1,1) for _ in range(9)]; assert R("PQZ.o.g")==1 and R("PQZ.o.mod")=='s',(R("PQZ.o.g"),R("PQZ.o.mod"))
    M([0xB0,R1+7,127]); assert R("PQZ.o.rec")==True; assert 'Record Q: On' in scr()[3]
    # knob 1 = the clip's live amount
    R("PQZ.o.g=0"); setup([.06,.56]); [ENCN(0,1) for _ in range(50)]; assert R("prClip().c.lq")==50 and N()==[.03,.53],(R("prClip().c.lq"),N())
    [ENCN(0,127) for _ in range(60)]; assert R("prClip().c.lq||0")==0 and N()==[.06,.56],N()
    # another mode button closes the page
    M([0xB0,R("P1B.CC.vol"),127]); M([0xB0,R("P1B.CC.vol"),0]); assert 'Live' not in scr()[0],scr()
    # Shift + Quantize toggles record quantize
    S_=R("P1B.CC.shift"); M([0xB0,S_,127]); TAPQ(); M([0xB0,S_,0]); assert R("PQZ.o.rec")==False
    # with the piano roll closed, the page quantizes the selected MIDI clip
    setup([.06,.56]); R("PQZ.o.str=100;selC=prClip().c.id;closePR()"); cid=R("selC"); TAPQ(); M([0xB0,R1,127])
    assert [round(x,4) for x in J("findClip('%s').c.notes.map(n=>n.s)"%cid)]==[0,.5]
    # the live slider in the piano roll header
    setup([.06,.56]); pg.wait_for_timeout(300); assert pg.is_visible('#prQl'),'no slider'
    pg.eval_on_selector('#prQl input',"e=>{e.value=100;e.dispatchEvent(new Event('input',{bubbles:true}))}"); assert N()==[0,.5],N(); assert pg.inner_text('#prQl b')=='100%'
    if SHOT: pg.screenshot(path=SHOT+'/live.png')
    pg.dispatch_event('#prQl','dblclick'); assert N()==[.06,.56],N()
    print(errs); assert not errs; print('PASS')
