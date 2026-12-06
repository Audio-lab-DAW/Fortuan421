#!/usr/bin/env python3
# for: task EQS S1
"""Task EQS S1: the Pro EQ's live spectrum from 421Thalamus. Stand-in engine (its 'caps' says devGr, devDuck and eqSpec), Fractals,
   the selected track gets a Pro EQ (Post), the devices panel shown: playing with 421Thalamus on, the page names the shown EQ to the
   engine ('eqspec' with its id), the EQ goes to the engine with p._nbid, a shown EQ no longer keeps the web engine awake; a meter line's
   "eqs" moves the drawn spectrum (two reports draw two different pictures, the peak where the report puts it); stopped (no reports)
   it rests (falls back to the web analysers, nothing taken from the engine); hidden: the engine is told (an empty list); 421Thalamus
   off: the web analysers draw as before; no console errors.
   python3 tools/ui-tests/taskEQS_1.py [index.html] [out dir]"""
import sys, os, json, base64, math
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.EQSTUB={caps:{ok:true,devGr:true,devDuck:true,eqSpec:true},asks:[]};window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){if(c==='eqspec')EQSTUB.asks.push(Object.assign({at:performance.now()},o));return Promise.resolve(c==='caps'?EQSTUB.caps:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
P = 200
def pt(hz): return round(math.log(hz / 10) / (math.log(2200) / (P - 1)))
def curve(peak_hz, peak_db=-12, floor=-100):
    k = pt(peak_hz); out = bytearray()
    for i in range(P):
        db = peak_db - 6 * abs(i - k) if abs(i - k) < 8 else floor
        out.append(max(0, min(255, round((12 - db) * 2))))
    return base64.b64encode(bytes(out)).decode()
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof eqsGet==='function'&&typeof eqsAt==='function'&&typeof EQS_HOOKS.stat==='function'"), 'the block is in the page (eqsGet, eqsAt, EQS_HOOKS.stat)')
    tid = J("(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return'&&!(t.fx||[]).some(f=>f.p&&f.p.src!=null))||S.tracks.find(t=>t.inst)||{}).id")
    fid = J("(()=>{const t=trkById(" + json.dumps(tid) + ");pushUndo();for(const f of t.fx||[])if(/^(comp|limit|ott|mband|duck|gate|eq)$/.test(f.type))f.on=false;const f=mkFx('eq');f.p.an='post';t.fx.unshift(f);selectTrack(" + json.dumps(tid) + ");changed(true);renderFx();return f.id})()")
    pg.wait_for_timeout(1500)
    R("document.getElementById('fx').style.display='';PWZ.visAt=-1e9")
    ok(J("nbFxP(trkById(" + json.dumps(tid) + ").fx.find(f=>f.id===" + json.dumps(fid) + "))._nbid") == str(fid) and J("nbFxP({id:'x',type:'comp',p:{}})._nbid||null") is None, 'the Pro EQ goes to the engine with its id (p._nbid), other devices unchanged')
    sel = "selT=" + json.dumps(tid) + ";PWR.needKey='';S.click=false"
    R("stop();NBE.on=NBE.ready=true;PWG.caps=null;PWD.caps=null;EQSN.caps=null;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(4000)
    st = J("(()=>({why:pwcWhy(),rest:PWZ.on,caps:EQSN.caps,asks:EQSTUB.asks.slice(-3),want:[...EQSN.want.keys()]}))()")
    print('playing, a Pro EQ shown:', json.dumps(st)[:400])
    ok(st['caps'] is True and str(fid) in st['want'], 'the shown EQ is wanted (vizEQ2 asks while it draws)', st)
    ok(st['asks'] and str(fid) in st['asks'][-1]['ids'].split(',') and st['asks'][-1]['pre'] == '', "the engine is told: 'eqspec' with the EQ's id, no pre for Post", st['asks'])
    ok(st['why'] != 'display' and st['rest'], 'a shown Pro EQ no longer keeps the web engine awake (it rests)', st)
    # reports move the drawing: draw vizEQ2 into a canvas of our own with two different reports
    DRAW = ("(()=>{const f=trkById(" + json.dumps(tid) + ").fx.find(x=>x.id===" + json.dumps(fid) + "),X=vizInst(f),c=document.createElement('canvas');c.width=600;c.height=200;const g=c.getContext('2d');"
            "vizEQ2(g,600,200,f,X);const d=g.getImageData(0,0,600,200).data;let s=0;for(let i=0;i<d.length;i+=4)s=(s*31+d[i]+d[i+1]*7+d[i+2]*13)>>>0;"
            "const top=x=>{for(let y=0;y<200;y++){const i=(y*600+x)*4;if(d[i+2]-d[i]>70&&d[i+2]>150)return y}return 200};return{h:s,c1k:top(Math.round(fX(1000,600))),c100:top(Math.round(fX(100,600)))}})()")
    def feed(hz):
        R("nbMIn({ids:[],t:[],m:[.2,.2,.1,.1,1],playing:true,eqs:{" + json.dumps(str(fid)) + ":[" + json.dumps(curve(hz)) + "]}})")
        pg.wait_for_timeout(35)  # task EQS S2: reports come about 30 a second; the picture glides between them
    R("stop()"); pg.wait_for_timeout(500); R("NBE.on=NBE.ready=true;EQSN.d.clear()")
    for k in range(8): feed(1000)
    g0 = J("EQSN.got"); a = J(DRAW); g1 = J("EQSN.got")
    for k in range(12): feed(100)
    bb = J(DRAW)
    print('drawn:', a, bb)
    ok(g1 > g0 and a['h'] != bb['h'], 'the spectrum is drawn from the reports: two reports, two pictures', [a['h'], bb['h']])
    ok(a['c1k'] < bb['c1k'] and bb['c100'] < a['c100'], 'the peak is where the report puts it (1 kHz, then 100 Hz)', [a, bb])
    v = J("(()=>{const D=EQSN.d.get(" + json.dumps(str(fid)) + ");return{at1k:eqsAt(D.post,1000),at100:eqsAt(D.post,100)}})()")
    ok(v['at100'] > -20 and v['at1k'] < -45, 'smoothed like the analysers: the old peak has fallen, the new one is up', v)
    pg.wait_for_timeout(600)
    g2 = J("EQSN.got"); J(DRAW); g3 = J("EQSN.got")
    ok(g3 == g2 and J("eqsGet(trkById(" + json.dumps(tid) + ").fx.find(x=>x.id===" + json.dumps(fid) + "),'post')||null") is None, 'no reports (stopped): it rests, the drawing falls back to the web analysers', [g2, g3])
    # hidden: the engine is told an empty list
    n0 = J("EQSTUB.asks.length"); R("document.getElementById('fx').style.display='none';selectTrack(S.tracks.find(t=>t.id!==" + json.dumps(tid) + "&&t.inst).id)"); pg.wait_for_timeout(2800)
    hid = J("EQSTUB.asks.slice(" + str(n0) + ")")
    ok(hid and hid[-1]['ids'] == '' and J("EQSN.want.size") == 0, 'hidden: the engine is told an empty list, nothing is wanted', hid[-2:])
    R("document.getElementById('fx').style.display='';selectTrack(" + json.dumps(tid) + ");renderFx()"); pg.wait_for_timeout(800)
    # 421Thalamus off: the web analysers as before
    R("NBE.on=NBE.ready=false;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(2500)
    off = J("(()=>{const f=trkById(" + json.dumps(tid) + ").fx.find(x=>x.id===" + json.dumps(fid) + ");const n=INS.nfft;const c=document.createElement('canvas');c.width=300;c.height=100;vizEQ2(c.getContext('2d'),300,100,f,vizInst(f));return{e:eqsGet(f,'post')||null,nf:INS.nfft-n,rest:PWZ.on,why:pwcWhy()}})()")
    R("stop()")
    ok(off['e'] is None and off['nf'] >= 1 and not off['rest'], '421Thalamus off: the web analysers draw the spectrum, the web engine runs', off)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
