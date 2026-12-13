# for: task PHM
# Push 1 Repeat, Scales and Quantize: a short press switches (preview at once, real switch at the release), a hold shows the hold page
# and switches nothing (task PHM).
import sys, os, json
REPO=os.environ.get('REPO',os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..'))
sys.path.insert(0, os.path.join(REPO,'tools/test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC=open(REPO+'/index.html',encoding='utf-8').read()
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=["--use-angle=swiftshader","--enable-unsafe-swiftshader"])
    pg=b.new_context(viewport={'width':1600,'height':1000}).new_page(); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e)[:300])); pg.on('console',lambda m:errs.append(m.text[:300]) if 'Push hold' in m.text else None)
    pg.route('https://app.test/**',alsong(lambda r:r.fulfill(status=200,content_type='text/html',body=SRC) if r.request.url.endswith('.html') else r.fulfill(status=404,body='')))
    pg.add_init_script("if(!localStorage.getItem('audiolab-ui'))localStorage.setItem('audiolab-ui',JSON.stringify({splash:false}))")
    pg.goto('https://app.test/index.html'); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version",timeout=90000); pg.wait_for_timeout(3000)
    R=lambda c:pg.evaluate("c=>AudioLab.run(c)",c); J=lambda c:json.loads(R("JSON.stringify("+c+")")); W=pg.wait_for_timeout
    R("openDemoFractals()"); W(3000)
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst');selectTrack(t.id)})()")
    R("""(()=>{CTL.sysex=true;window.__out=[];const pf=CTL.profs.find(p=>p.id==='push1'),d={id:'push-t',name:'Ableton Push Live Port',prof:pf,out:{send(a){window.__out.push(Array.from(a))}}};CTL.devs.set(d.id,d);pf.attach(d);window.__pd=d;window.__pf=pf})()""")
    W(300)
    M=lambda a:R("__pf.msg(__pd,%s)"%json.dumps(a)); scr=lambda:J("__pd.p1.disp")
    RP,SC,QZ,SH=R("PRP.CC"),R("P1.CC.scales"),R("P1B.CC.quant"),R("P1B.CC.shift"); ENC=J("P1.ENC"); MS=R("PHM_REPEAT_MS")
    dn=lambda n:M([0xB0,n,127]); up=lambda n:M([0xB0,n,0]); tap=lambda n:R('(__pf.msg(__pd,[0xB0,%d,127]),__pf.msg(__pd,[0xB0,%d,0]))'%(n,n))
    on=lambda:R("PRP.on"); arp=lambda:'Style' in scr()[0]; led=lambda n:[m[2] for m in J("__out") if m[0]==0xB0 and m[1]==n]
    assert MS>=100 and R("PHM_SCALES_MS")>=100 and R("PHM_QUANT_MS")>=100
    # 1 a tap in one go switches Repeat as before, a second tap switches it back
    tap(RP); assert on() and arp(),scr(); tap(RP); assert not on() and not arp(),scr()
    # in-page press / wait / release, with a snapshot after the press, before the release and after it (round trips are too slow to time)
    R("""window.__snap=()=>AudioLab.run("({s:__pd.p1.disp.slice(),on:PRP.on,held:PRP.held.size,sc:[!!__pd.p1.scales,!!__pd.p1.scOn],q:pqpShown(__pd),h:PHM.h?PHM.h.key:'',p:PHM.p?PHM.p.key:''})");
      window.__press=async(n,ms,mid)=>{const o=[],L=AudioLab.run('LT');const t0=performance.now();L.miT=t0;__pf.msg(__pd,[0xB0,n,127]);const t=performance.now()-t0;o.push(__snap());await new Promise(r=>setTimeout(r,ms));o.push(__snap());L.miT=t0+ms;if(mid)for(const m of mid)__pf.msg(__pd,m);o.push(__snap());__pf.msg(__pd,[0xB0,n,0]);L.miT=null;o.push(__snap());o.push(t);return o}""")
    P=lambda n,ms,mid=None:pg.evaluate("([n,ms,mid])=>__press(n,ms,mid)",[n,ms,mid]); HOLD=MS+120
    # 2 press: the screen shows the arpeggiator at once, nothing is switched yet; the release (a short press) switches it
    a,b_,_,c,t=P(RP,60); assert 'Style' in a['s'][0] and not a['on'] and a['p']=='repeat',a; assert t<30,('preview took',t); assert not b_['on']; assert c['on'] and 'Style' in c['s'][0] and not c['p'],c
    # 3 arpeggiator on with a held pad, then HOLD Repeat: preview says off, the arpeggiator and its held note are never touched,
    #   the hold page comes (knobs change nothing, pads still play), the release goes back and switches nothing
    M([0x90,60,100]); assert R("PRP.held.size")>=1,'no held pad in the arpeggiator'; o0=J("prpS()")
    R("__out.length=0"); a,b_,m,c,t=P(RP,HOLD,[[0xB0,e,1] for e in ENC for _ in range(6)]+[[0x90,64,100]])
    assert 'Style' not in a['s'][0] and a['on'] and a['held']>=1,a
    assert 'Hold menu' in b_['s'][0] and 'It stays on' in b_['s'][3] and b_['on'] and b_['held']>=1 and b_['h']=='repeat',b_
    assert 'Hold menu' in m['s'][0] and m['held']>=2,m; assert J("prpS()")==o0
    assert c['on'] and 'Style' in c['s'][0] and not c['h'] and c['held']>=1,c; assert 6 in led(RP),led(RP); M([0x80,64,0]); M([0x80,60,0])
    # 4 two quick taps = off and on again
    P(RP,40); P(RP,40); assert on() and arp(); tap(RP); assert not on()
    # 5 Scales: tap opens the page (and turns Scales on), hold leaves everything as it is
    st=lambda:J("[!!__pd.p1.scales,!!__pd.p1.scOn]")
    a,_,_,c,_=P(SC,50); assert 'Root' in a['s'][0] and a['sc']==[False,False],a; assert c['sc']==[True,True] and 'Root' in c['s'][0],c
    a,b_,_,c,_=P(SC,HOLD); assert 'Root' not in a['s'][0] and a['sc']==[True,True],a; assert 'Hold menu' in b_['s'][0] and 'It stays on' in b_['s'][3],b_; assert c['sc']==[True,True] and 'Root' in c['s'][0],c
    tap(SC); assert st()==[False,False],st()
    R('__out.length=0;__h0=0'); a,b_,_,c,_=P(SC,HOLD,[[0x90,36,0]]); W(250); assert 1 in led(SC) and not set(led(SC))&{2,3,5,6},led(SC)  # held while off: steady, never a blink
    a,b_,_,c,_=P(SC,HOLD); assert 'Root' in a['s'][0] and a['sc']==[False,False]; assert 'It stays off' in b_['s'][3]; assert c['sc']==[False,False] and 'Root' not in c['s'][0],c
    # 6 Quantize (acts at the press): page on at once; a hold takes it back and shows the hold page; a tap keeps it
    qs=lambda:R("pqpShown(__pd)")
    a,b_,_,c,_=P(QZ,HOLD); assert a['q'] and 'Strength' in a['s'][0],a; assert not b_['q'] and 'Hold menu' in b_['s'][0],b_; assert not c['q'] and 'Strength' not in c['s'][0] and 'Hold menu' not in c['s'][0],c
    a,_,_,c,_=P(QZ,50); assert a['q'] and c['q'] and 'Strength' in c['s'][0]
    a,b_,_,c,_=P(QZ,HOLD); assert not a['q'] and b_['q'] and b_['h']=='quant' and c['q'] and 'Strength' in c['s'][0],(a,b_,c); tap(QZ); assert not qs()
    # 7 Shift + button goes straight through (no preview, no hold page)
    rq=R("PQZ.o.rec"); dn(SH); a,b_,_,c,_=P(QZ,HOLD); up(SH); assert not a['p'] and not b_['h'] and R("PQZ.o.rec")!=rq,(a,b_); dn(SH); tap(QZ); up(SH); assert R("PQZ.o.rec")==rq and not qs()
    # Shift held: a steady light, no pulse
    R('__out.length=0'); dn(SH); W(700); up(SH); assert len(led(SH))<=4,led(SH)  # press and release only, no pulse in between
    # 8 Repeat pressed, then Scales before the hold time: Repeat counts as a tap, Scales starts its own press
    R('window.__m8=[]'); a,_,m,c,_=P(RP,30,[[0xB0,SC,127]]); assert m['on'] and m['p']=='scales',m; up(SC); tap(SC) if st()!=[True,True] else None; assert st()==[True,True]; tap(SC); assert st()==[False,False],st(); tap(RP); tap(RP) if on() else None; assert not on()
    # 9 a late timer cannot make a tap out of a hold: the message times decide
    R("(__pf.msg(__pd,[0xB0,%d,127]),PHM.p.t0-=1000,__pf.msg(__pd,[0xB0,%d,0]))"%(RP,RP)); assert not on() and R("PHM.p")is None and R("PHM.h")is None and not arp(),scr()
    # 10 the hold time from Settings (UI.p1hold) is used
    R("UI.p1hold=100"); a,b_,_,c,_=P(RP,150); assert 'Hold menu' in b_['s'][0] and not c['on'],b_; R("delete UI.p1hold")
    a,b_,_,c,_=P(RP,110); assert 'Hold menu' not in b_['s'][0] and c['on'],b_; tap(RP); assert not on()
    # 11 a filled page gets the knobs and the buttons under the screen
    R("window.__hp=[];PHM_HOOKS.page('repeat',{disp(d){PHM_HOOKS.line(d,0,'MY PAGE '+__hp.length)},enc(d,i,raw){__hp.push('e'+i)},btn(d,k,on){if(on)__hp.push('b'+k)}})")
    a,b_,m,c,_=P(RP,HOLD,[[0xB0,ENC[2],1],[0xB0,R("P1B.ROW1")+1,127]]); assert b_['s'][0].startswith('MY PAGE 0'),b_; assert J("__hp")==['e2','b1'] and m['s'][0].startswith('MY PAGE 2'),m; R("delete PHM.pages.repeat")
    # 13 (task PHM 3) a release that looks like an echo of a light step (the pulse sends CC, button, 0) is not thrown away: no stuck hold page
    for K in (SC,RP,QZ):
        R("(()=>{const m=ctlMsg,e=ctlEcho;m(__pd,[0xB0,%d,127]);e([0xB0,%d,0]);m(__pd,[0xB0,%d,0])})()"%(K,K,K)); W(HOLD)
        assert R("PHM.h")is None and R("PHM.p")is None and 'Hold menu' not in scr()[0],(K,scr())
        R("(()=>{const m=ctlMsg,e=ctlEcho;e([0xB0,%d,127]);m(__pd,[0xB0,%d,127]);m(__pd,[0xB0,%d,0])})()"%(K,K,K)); W(60)  # and back (a press right after a light step counts too)
    assert st()==[False,False] and not on() and not qs(),(st(),on(),qs())
    # a stuck hold page (the release really lost): another of the three buttons or a mode button leaves it
    R("__pf.msg(__pd,[0xB0,%d,127])"%SC); W(HOLD); assert 'Hold menu' in scr()[0]; R("(__pf.msg(__pd,[0xB0,%d,127]),__pf.msg(__pd,[0xB0,%d,0]))"%(R("P1B.CC.vol"),R("P1B.CC.vol"))); assert R("PHM.h")is None and 'Hold menu' not in scr()[0],scr()
    R("(__pf.msg(__pd,[0xB0,%d,127]),__pf.msg(__pd,[0xB0,%d,0]))"%(R("P1B.CC.vol"),R("P1B.CC.vol")))
    R("__pf.msg(__pd,[0xB0,%d,127])"%SC); W(HOLD); assert 'Hold menu' in scr()[0]; tap(RP); assert R("PHM.h")is None and 'Hold menu' not in scr()[0],scr(); tap(RP) if on() else None
    # 14 random taps, holds, overlaps and light echoes on the three buttons, through the real input path: it always ends out of the hold page
    seq=pg.evaluate("""async([keys,seed,n])=>{let x=seed;const rnd=()=>{x=(x*1664525+1013904223)>>>0;return x/4294967296},m=AudioLab.run('ctlMsg'),e=AudioLab.run('ctlEcho'),sl=t=>new Promise(r=>setTimeout(r,t)),down=new Set(),log=[];
      for(let i=0;i<n;i++){const k=keys[Math.floor(rnd()*keys.length)],r=rnd();
        if(down.has(k)){if(rnd()<.5)e([0xB0,k,0]);m(__pd,[0xB0,k,0]);down.delete(k);log.push('u'+k)}else{if(rnd()<.3)e([0xB0,k,127]);m(__pd,[0xB0,k,127]);down.add(k);log.push('d'+k)}
        await sl(r<.4?5+rnd()*60:r<.7?150+rnd()*60:220+rnd()*200)}
      for(const k of down){e([0xB0,k,0]);m(__pd,[0xB0,k,0])}await sl(400);return log.join(' ')}""",[[SC,RP,QZ],int(os.environ.get('SEED','20261213')),int(os.environ.get('N','70'))])
    assert R("PHM.h")is None and R("PHM.p")is None and 'Hold menu' not in scr()[0],(seq,scr())
    # 12 the Push goes away while a button is down: nothing left behind
    dn(RP); R("__pf.bye(__pd)"); assert R("PHM.p")is None and R("PHM.h")is None; W(MS+100)
    print(errs); assert not errs; print('PASS')
