# for: task PQZ 5
# Push 1 Quantize button: press = quantize, hold = settings on the knobs, Shift = record quantize.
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
        R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.clips.some(c=>c.notes)),c=t.clips.find(c=>c.notes);c.off=0;S.bpm=120;c.notes="+json.dumps([{'p':60+i,'s':s,'l':.3,'v':.8} for i,s in enumerate(starts)])+";openPR(t,c);PR.snap=.25;Object.assign(PQZ.o,{g:0,mod:'s',str:100,sw:50,st:true,en:false,ln:false,rg:0,ob:0,ch:false,pk:100})})()")
    N=lambda:[round(x,4) for x in J("prClip().c.notes.map(n=>n.s)")]
    # a fake Push 1
    R("""(()=>{CTL.sysex=true;const pf=CTL.profs.find(p=>p.id==='push1'),d={id:'push-t',name:'Ableton Push Live Port',prof:pf,out:{send(a){}}};CTL.devs.set(d.id,d);pf.attach(d);window.__pd=d;window.__pf=pf})()""")
    M=lambda a:R("__pf.msg(__pd,%s)"%json.dumps(a)); scr=lambda:J("__pd.p1.disp"); Q=R("P1B.CC.quant"); ENC=J("P1.ENC")
    # press + release = quantize the piano roll clip with the settings
    setup([.06,.56]); pg.wait_for_timeout(300); M([0xB0,Q,127]); a=scr(); M([0xB0,Q,0]); assert N()==[0,.5],N(); assert 'Strength' in a[0] and '100%' in a[1] and 'Quantize' in a[3],a
    b=scr(); assert 'Strength' not in b[0],b
    # hold + knob 2 = strength down, release keeps the setting and does not quantize
    setup([.06,.56]); M([0xB0,Q,127]); [M([0xB0,ENC[1],127]) for _ in range(50)]; a=scr(); M([0xB0,Q,0]); assert R("PQZ.o.str")==50 and '50%' in a[1] and 'keep' in a[3],(R("PQZ.o.str"),a); assert N()==[.06,.56]
    # knob 1 steps the grid, knob 8 switches record quantize
    M([0xB0,Q,127]); [M([0xB0,ENC[0],1]) for _ in range(9)]; assert R("PQZ.o.g")==1 and R("PQZ.o.mod")=='s',(R("PQZ.o.g"),R("PQZ.o.mod")); [M([0xB0,ENC[7],1]) for _ in range(3)]; assert R("PQZ.o.rec")==True; M([0xB0,Q,0])
    # Shift + Quantize toggles record quantize
    S_=R("P1B.CC.shift"); M([0xB0,S_,127]); M([0xB0,Q,127]); M([0xB0,Q,0]); M([0xB0,S_,0]); assert R("PQZ.o.rec")==False
    # with the piano roll closed, a press quantizes the selected MIDI clip
    setup([.06,.56]); R("PQZ.o.g=0;PQZ.o.str=100;selC=prClip().c.id;closePR()"); cid=R("selC"); M([0xB0,Q,127]); M([0xB0,Q,0])
    assert [round(x,4) for x in J("findClip('%s').c.notes.map(n=>n.s)"%cid)]==[0,.5]
    print(errs); assert not errs; print('PASS')
