#!/usr/bin/env python3
# for: task PHY3
"""Task PHY3 P1: the physical panel kit and Prism ('prism'), the page side. Every id of docs/physical-devices.md section 1 with its range and
   default; in the browser under 'Tone'; every id reaches the engine message; the commands; the ten presets; the group-delay curve matches
   docs/physical-dsp.md's reference table; saved as .421 and reopened; the picture draws; no console errors.
   python3 tools/ui-tests/taskPHY3_1.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
NUMS = {'amt': (0, 256, 32), 'pitch': (30, 12000, 800), 'spread': (0, 100, 50), 'fb': (0, 95, 0), 'tone': (500, 20000, 8000), 'sdepth': (0, 6, 2),
        'xlo': (40, 1000, 150), 'xhi': (1000, 12000, 3000), 'trans': (0, 100, 0), 'mix': (0, 100, 100)}
SWS = {'dir': 'Down', 'sync': 'Off', 'band': 'All'}
STUB = """window.PHC=[];const PHAPI={live(){},cmd(c,o){PHC.push([c,o]);return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){PHC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=PHAPI;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    ok(R("!!FXDEF.prism&&FXDEF.prism.name==='Prism'&&!!FXIC.prism"), 'Prism is a device with its own icon')
    ok('prism' in J("(FXCAT.find(x=>x[0]==='Tone')||[0,[]])[1]"), "in the browser under 'Tone'")
    ok(J("FXDESC.prism").endswith('Plays in 421Thalamus only (desktop app); the web engine lets the sound through.'), 'web engine: says it plays in 421Thalamus only')
    R("selT=S.tracks[0].id;runCommand('fx.prism.add')")
    ok(J("S.tracks[0].fx.slice(-1)[0].type") == 'prism', 'the command fx.prism.add puts one on the selected track')
    R("window.PF=S.tracks[0].fx.slice(-1)[0]")
    P = J("PF.p"); D = J("FXDEF.prism.p"); bad = []
    for k, (lo, hi, d) in NUMS.items():
        if k not in D or abs(D[k][0] - lo) > 1e-9 or abs(D[k][1] - hi) > 1e-9 or abs(D[k][2] - d) > 1e-9 or abs(P.get(k, 1e9) - d) > 1e-9: bad.append((k, D.get(k), (lo, hi, d)))
    for k, d in SWS.items():
        if P.get(k) != d: bad.append((k, P.get(k), d))
    ok(not bad, 'every id of the contract with its range and default', bad[:6])
    R(STUB + "NBE.on=true;NBE.ready=true")
    M = J("nbFx(S.tracks[0].fx).find(x=>x.type==='prism')")
    miss = [k for k in list(NUMS) + list(SWS) if k not in (M or {}).get('p', {})]
    ok(M and not miss, 'every id reaches the engine message (nbFx)', miss[:6])
    R("PF.p.amt=96;PF.p.dir='Up';changed(false)")
    M = J("nbScene(true).scene.nodes[0].fx.find(x=>x.type==='prism').p")
    ok(M['amt'] == 96 and M['dir'] == 'Up', 'a knob and a switch change reach the scene')
    pre = J("Object.keys(FXPRE.prism)")
    ok(len(pre) == 11, 'default and ten presets', pre)
    # group delay of the defaults against docs/physical-dsp.md (Down): 100 200 400 800 1600 3200 6400 Hz
    gd = J("(()=>{const S=phyPrismSecs({amt:32,pitch:800,spread:50,dir:'Down'},48000);return[100,200,400,800,1600,3200,6400].map(f=>{const w=2*Math.PI*f/48000;let s=0;for(const[th,r]of S){const a=1-r*r,q=1+r*r;s+=a/(q-2*r*Math.cos(w-th))+a/(q-2*r*Math.cos(w+th))}return s/48000*1000})})()")
    want = [3.826, 13.313, 13.142, 6.776, 3.291, 0.941, 0.067]
    ok(all(abs(a - c) <= max(0.02, 0.02 * c) for a, c in zip(gd, want)), 'the group delay of the defaults matches the reference table', [round(x, 3) for x in gd])
    gu = J("(()=>{const S=phyPrismSecs({amt:32,pitch:800,spread:50,dir:'Up'},48000);return[1600,3200].map(f=>{const w=2*Math.PI*f/48000;let s=0;for(const[th,r]of S){const a=1-r*r,q=1+r*r;s+=a/(q-2*r*Math.cos(w-th))+a/(q-2*r*Math.cos(w+th))}return s/48000*1000})})()")
    ok(abs(gu[0] - 4.591) < .1 and abs(gu[1] - 4.826) < .1, 'Up matches the reference table', gu)
    R("renderFx()"); pg.wait_for_timeout(600)
    ok(J("document.querySelectorAll('#fxin .phdev .phs').length") == 6 and J("document.querySelectorAll('#fxin .phdev .phs [data-bk]').length") >= 13, 'the panel is laid out in sections with every control', J("document.querySelectorAll('#fxin .phdev .phs').length"))
    n0 = J("S.tracks[0].fx.length")
    R("PF.p.mix=37;PF.p.band='Mid';PF.p.sync='1/4';changed(false)"); want = J("PF.p")
    r = R("""(async()=>{const p={id:'phytest',name:'phy',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'phy.421'));const f=K.project.tracks[0].fx.find(x=>x.type==='prism');return f?f.p:null})()""")
    diff = [k for k in want if json.dumps(want[k]) != json.dumps((r or {}).get(k))]
    ok(r and not diff, 'saved as .421 and reopened: every value comes back', diff[:6])
    px = J("""(()=>{const c=document.createElement('canvas');c.width=600;c.height=260;const g=c.getContext('2d');FXDEF.prism&&VIZX.prism(g,600,260,PF);
      const d=g.getImageData(0,0,600,260).data;let n=0;for(let i=0;i<d.length;i+=4)if(d[i]+d[i+1]+d[i+2]>200)n++;return n})()""")
    ok(px > 300, 'the picture draws (prism, fan, delay curve)', px)
    ok(J("fmt(32,'ph:stg')") == '32 stages' and J("fmt(3,'ms')") == '3 ms', 'the new unit reads right; the shared ones unchanged')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
