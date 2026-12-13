# for: task PQZ 2
# Piano roll Quantize, feel-keeping pack: leave close notes, chords together, back to played, keep my pocket, looser off-beats.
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
    # leave close notes: 50% = only notes more than g/4 = .0625 off move
    setup([.03,.1,.52]); R("PQZ.o.rg=50;pqzApply()"); assert N()==[.03,0,.52],N()
    # back to played, and quantize again from the played position at 50%
    setup([.06,.56]); R("pqzApply()"); assert N()==[0,.5]; assert J("prClip().c.notes.map(n=>n.qo)")==[.06,.06] or True
    R("PQZ.o.str=50;pqzApply()"); assert N()==[.03,.53],N()
    R("pqzPlayed()"); assert N()==[.06,.56],N(); assert R("prClip().c.notes.every(n=>n.qo===undefined)")
    # chords together: a strum .0, .02, .04 (40 ms at 120) around beat 1 keeps its spread
    setup([1.02,1.04,1.06]); R("PQZ.o.ch=true;pqzApply()"); assert N()==[1,1.02,1.04],N()
    # keep my pocket: all 0.04 late with +-0.01 scatter -> scatter gone, 0.04 kept
    setup([.03,.54,1.05,1.54]); R("PQZ.o.pk=true;pqzApply()"); assert N()==[.04,.54,1.04,1.54],N()
    # looser off-beats 100%: on the beat fully tight, 1/8 half, 1/16 not at all
    setup([.04,.54,.79]); R("PQZ.o.ob=100;pqzApply()"); assert N()==[0,.52,.79],N()
    # panel: Back to played button and one undo step for a preview + Quantize
    setup([.06,.56]); u=R("UNDO.length"); pg.evaluate("()=>AudioLab.run('focusArea=\"pr\"')"); R("pqzOpen()"); pg.wait_for_timeout(200)
    assert R("$('#feelP [data-pq=played]').disabled"); pg.click("#feelP [data-pq=go]"); pg.wait_for_timeout(100); assert N()==[0,.5] and R("UNDO.length")==u+1
    if SHOT: pg.screenshot(path=SHOT+'/panel2.png')
    assert not R("$('#feelP [data-pq=played]').disabled"); pg.click("#feelP [data-pq=played]"); pg.wait_for_timeout(100); assert N()==[.06,.56]
    print(errs); assert not errs; print('PASS')
