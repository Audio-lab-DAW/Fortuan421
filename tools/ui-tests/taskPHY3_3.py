#!/usr/bin/env python3
# for: task PHY3
"""Task PHY3 P3: Filament ('fila'), instrument and effect, the page side: every id of docs/physical-devices.md sections 0 and 3 with range and default;
   instrument (13 -> 12 presets) and effect (1 preset); engine message; automation; a report of 38 floats is taken; the display draws for every model;
   saved and reopened; no console errors.   python3 tools/ui-tests/taskPHY3_3.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
NUMS = {'loss': (.05, 60, 4), 'bright': (0, 100, 60), 'stiff': (0, 100, 0), 'nonlin': (0, 100, 0), 'symp': (-90, 0, -90),
        'hard': (0, 100, 50), 'bpres': (0, 100, 50), 'bspd': (0, 100, 50), 'noise': (-90, 0, -90), 'strike': (0, 100, 23), 'pick': (0, 100, 20), 'pwid': (0, 100, 50),
        'voices': (1, 8, 4), 'glide': (0, 2000, 0), 'tune': (-36, 36, 0), 'fine': (-100, 100, 0), 'mix': (0, 100, 100)}
SWS = {'body': 'String', 'len': 'Real', 'syset': 'Fifths', 'bodyr': 'None', 'mode': 'Instrument', 'ksrc': 'Fixed', 'knote': 'C3'}
STUB = """window.PHC=[];const PHAPI={live(){},cmd(c,o){PHC.push([c,o]);return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){PHC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=PHAPI;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    def chk(P, D, what):
        bad = []
        for k, (lo, hi, d) in NUMS.items():
            if k not in D or abs(D[k][0] - lo) > 1e-9 or abs(D[k][1] - hi) > 1e-9 or abs(D[k][2] - d) > 1e-9: bad.append((k, D.get(k), (lo, hi, d)))
            if abs(P.get(k, 1e9) - d) > 1e-9: bad.append((k, 'value', P.get(k)))
        for k, d in SWS.items():
            if P.get(k) != d: bad.append((k, P.get(k), d))
        ok(not bad, what + ': every id with its range and default', bad[:6])
    ok(R("!!FXDEF.fila&&FXDEF.fila.name==='Filament'&&!!FXIC.fila&&!!PRESETS.fila"), 'Filament is an effect and an instrument')
    R("selT=S.tracks[0].id;runCommand('inst.fila.add')")
    ok(J("S.tracks.slice(-1)[0].inst.preset") == 'fila', 'the command inst.fila.add puts an instrument track')
    chk(J("S.tracks.slice(-1)[0].inst"), J("FXDEF.fila.p"), 'instrument')
    ok(len(J("Object.keys(IPRE.fila[0])")) == 12, 'instrument: default and 11 presets', J("Object.keys(IPRE.fila[0])"))
    R("window.FI=S.tracks.slice(-1)[0].inst;instApply(FI,'bowedcello')")
    ok(J("FI.exc") == 'Bow', 'a preset puts in its values', J("[FI.exc,FI.body]"))
    R("S.tracks[0].fx.push(mkFx('fila'));window.FF=S.tracks[0].fx.slice(-1)[0]")
    P = J("FF.p")
    ok(P.get('mode') == 'Effect' and P.get('exc') == 'Audio', 'effect: mode Effect and exciter Audio by default')
    ok(len(J("Object.keys(FXPRE.fila)")) == 2, 'effect: default and the one Effect preset', J("Object.keys(FXPRE.fila)"))
    R(STUB + "NBE.on=true;NBE.ready=true")
    M = J("nbFx(S.tracks[0].fx).find(x=>x.type==='fila')")
    miss = [k for k in list(NUMS) + list(SWS) if k not in (M or {}).get('p', {})]
    ok(M and not miss, 'effect: every id reaches the engine message (nbFx)', miss[:6])
    ok(J("paEnum().some(e=>e.id==='c:'+S.tracks.slice(-1)[0].id+':fl:nonlin')"), 'every knob can be automated (c:<track>:fl:nonlin)')
    # a 38-float report for the instrument is kept
    R("(()=>{const t=S.tracks.slice(-1)[0];phiIs(String(t.id));PHYI.ix.add(String(t.id));nbMIn({di:{[String(t.id)]:Array.from({length:38},(_, i)=>i<32?Math.sin(i/5):0.4)}})})()")
    ok(J("(()=>{const s=PHYI.st.get(String(S.tracks.slice(-1)[0].id));return !!s&&s.v.length===38&&Math.abs(s.v[5]-Math.sin(1))<1e-5&&s.v[35]>.39})()"), 'the engine report (38 floats) is taken')
    px = J("""(()=>{const c=document.createElement('canvas');c.width=600;c.height=260;const g=c.getContext('2d');let n=0;
      for(const b of['String','Stiff string','Tube (reed)','Tube (jet)'])for(const rep of[null,Float32Array.from({length:38},(_, i)=>i<32?Math.sin(i/5):.4)]){g.clearRect(0,0,600,260);phyFilaPaint(g,600,260,{p:{body:b,symp:-20,strike:23,pick:20,pwid:50,loss:4}},rep,1);
      const d=g.getImageData(0,0,600,260).data;let m=0;for(let i=0;i<d.length;i+=4)if(d[i]+d[i+1]+d[i+2]>200)m++;if(m>100)n++}return n})()""")
    ok(px == 8, 'the display draws for all 4 models, with and without a report', px)
    R("selT=S.tracks.slice(-1)[0].id;renderFx()"); pg.wait_for_timeout(600)
    ok(J("!!document.querySelector('#fxin .phid canvas.phiviz')&&document.querySelectorAll('#fxin .phid .phis').length>=5"), 'the instrument panel has the display and its sections')
    R("FI.symp=-12;FI.len='2';changed(false)")
    r = R("""(async()=>{const p={id:'phytest3',name:'phy',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'phy.421'));const t=K.project.tracks.find(x=>x.inst&&x.inst.preset==='fila');return t?JSON.stringify([t.inst.symp,t.inst.len]):null})()""")
    ok(r == '[-12,"2"]', 'saved as .421 and reopened', r)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
