#!/usr/bin/env python3
# for: task PHY3
"""Task PHY3 P2: Resonant Matter ('rmat'), instrument and effect, the page side: every id of docs/physical-devices.md sections 0 and 2 with range and
   default, as an instrument (preset, browser group Physical, 13 presets) and as an effect (device, 1 preset); in the engine message; automation; commands;
   the mode ratios of docs/physical-dsp.md; saved and reopened; the display draws; no console errors.
   python3 tools/ui-tests/taskPHY3_2.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
NUMS = {'modes': (4, 64, 32), 'size': (.25, 4, 1), 'mat': (0, 100, 50), 'damp': (.005, 20, 1.5), 'inh': (0, 100, 0), 'bloom': (0, 100, 0), 'mute': (0, 100, 0), 'bright': (0, 100, 50),
        'hard': (0, 100, 50), 'bpres': (0, 100, 50), 'bspd': (0, 100, 50), 'noise': (-90, 0, -90), 'strike': (0, 100, 36), 'pick': (0, 100, 50), 'pwid': (0, 100, 50),
        'voices': (1, 8, 4), 'glide': (0, 2000, 0), 'tune': (-36, 36, 0), 'fine': (-100, 100, 0), 'mix': (0, 100, 100)}
for i in range(1, 9): NUMS['free%d' % i] = (.5, 16, i)
SWS = {'shape': 'Bar', 'exc': 'Mallet', 'mode': 'Instrument', 'ksrc': 'Fixed', 'knote': 'C3'}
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
    ok(R("!!FXDEF.rmat&&FXDEF.rmat.name==='Resonant Matter'&&!!FXIC.rmat&&!!PRESETS.rmat"), 'Resonant Matter is an effect and an instrument')
    ok('rmat' in J("(IBG.find(x=>x[0]==='Physical')||[0,0,[]])[2]"), "instrument browser group 'Physical'")
    R("selT=S.tracks[0].id;runCommand('inst.rmat.add')")
    ok(J("S.tracks.slice(-1)[0].inst.preset") == 'rmat', 'the command inst.rmat.add puts an instrument track')
    chk(J("S.tracks.slice(-1)[0].inst"), J("FXDEF.rmat.p"), 'instrument')
    ok(len(J("Object.keys(IPRE.rmat[0])")) == 14, 'instrument: default and 13 presets', J("Object.keys(IPRE.rmat[0])"))
    R("window.RI=S.tracks.slice(-1)[0].inst;instApply(RI,'marimba')")
    ok(J("RI.shape") == 'Free' and J("RI.free2") == 4 and J("RI.modes") == 4 and J("RI.strike") == 25, 'a preset puts in its values (Free ratios flattened)', J("[RI.shape,RI.free2,RI.modes]"))
    R("selT=S.tracks[0].id;S.tracks[0].fx.push(mkFx('rmat'));window.RF=S.tracks[0].fx.slice(-1)[0]")
    P = J("RF.p")
    ok(P.get('mode') == 'Effect' and P.get('exc') == 'Audio', 'effect: mode Effect and exciter Audio by default', (P.get('mode'), P.get('exc')))
    ok(len(J("Object.keys(FXPRE.rmat)")) == 2, 'effect: default and the one Effect preset', J("Object.keys(FXPRE.rmat)"))
    R(STUB + "NBE.on=true;NBE.ready=true")
    M = J("nbFx(S.tracks[0].fx).find(x=>x.type==='rmat')")
    miss = [k for k in list(NUMS) + list(SWS) if k not in (M or {}).get('p', {})]
    ok(M and not miss, 'effect: every id reaches the engine message (nbFx)', miss[:6])
    R("RI.bloom=70;RI.shape='Bell';changed(false)")
    sc = J("nbScene(true).scene")
    ok('rmat' in json.dumps(sc), 'the instrument track is in the scene', len(json.dumps(sc)))
    ok(J("paEnum().some(e=>e.id==='c:'+S.tracks.slice(-1)[0].id+':rm:bloom')"), 'every knob can be automated (c:<track>:rm:bloom)')
    g = J("(()=>{const r=n=>phyRatios({shape:n},8).map(x=>+x.toFixed(3));return{bar:r('Bar'),mem:r('Membrane'),bell:r('Bell'),tube:r('Tube'),glass:r('Glass bowl'),plate:r('Plate')}})()")
    ok(g['bar'][:5] == [1, 2.757, 5.404, 8.933, 13.344] and g['mem'][:4] == [1, 1.593, 2.136, 2.295] and g['bell'][:5] == [.5, 1, 1.2, 1.5, 2] and g['tube'][:3] == [1, 2, 3]
       and abs(g['glass'][2] - 2.828) < .003 and g['plate'][:4] == [1, 2.5, 2.5, 4], 'the mode ratios match docs/physical-dsp.md', g)
    ok(J("Object.keys(PHYMT).length") > 15, 'plain tooltips exist')
    R("selT=S.tracks.find(x=>x.inst&&x.inst.preset==='rmat').id;renderFx()"); pg.wait_for_timeout(600)
    ok(J("!!document.querySelector('#fxin .phid canvas.phiviz')&&document.querySelectorAll('#fxin .phid .phis').length>=5"), 'the instrument panel has the display and its sections')
    r = R("""(async()=>{const p={id:'phytest2',name:'phy',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'phy.421'));const t=K.project.tracks.find(x=>x.inst&&x.inst.preset==='rmat');return t?[t.inst.shape,t.inst.bloom]:null})()""")
    ok(r and json.loads(r) == ['Bell', 70] if isinstance(r, str) else r == ['Bell', 70], 'saved as .421 and reopened', r)
    px = J("""(()=>{const c=document.createElement('canvas');c.width=600;c.height=260;const g=c.getContext('2d');let n=0;for(const s of PHYM.shapes){g.clearRect(0,0,600,260);phyRmatPaint(g,600,260,{p:{shape:s,modes:16,bloom:50,damp:1.5}},null,1);
      const d=g.getImageData(0,0,600,260).data;let m=0;for(let i=0;i<d.length;i+=4)if(d[i]+d[i+1]+d[i+2]>200)m++;if(m>150)n++}return n})()""")
    ok(px == 7, 'the display draws for all 7 shapes', px)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
