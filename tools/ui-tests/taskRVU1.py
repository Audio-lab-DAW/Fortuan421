#!/usr/bin/env python3
# for: task RV-U1
"""Task RV-U1: Synapse ('snps'), the page side. Every id with its range and default; in the browser under 'Pitch & voice'; the command
   fx.snps.add; every id and the model reach the engine message; fxLat = the engine's delay (367 at 48 kHz); presets; saved as .421 and
   reopened; the picture draws from a fake engine report and repaints only when the report changes; screenshots of the panel.
   python3 tools/ui-tests/taskRVU1.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
NUMS = {'in': (-24, 24, 0), 's1': (-3, 3, 0), 's2': (-3, 3, 0), 's3': (-3, 3, 0), 's4': (-3, 3, 0), 'width': (0, 200, 100), 'noise': (-60, 12, 0),
        'gate': (-100, -20, -100), 'mix': (0, 100, 100), 'level': (-60, 12, 0)}
STUB = """window.PHC=[];const PHAPI={live(){},cmd(c,o){PHC.push([c,o]);return Promise.resolve(c==='caps'?{ok:true,synapse:true}:{ok:true})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){PHC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=PHAPI;"""
with sync_playwright() as sync:
    if os.environ.get('PW_CHROME'):   # a machine without Playwright's own browser: PW_CHROME=/usr/bin/google-chrome
        _l = sync.chromium.launch; sync.chromium.launch = lambda **k: _l(executable_path=os.environ['PW_CHROME'], **k)
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Beat', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    ok(R("!!FXDEF.snps&&FXDEF.snps.name==='Synapse'&&!!FXIC.snps"), 'Synapse is a device with its own icon')
    ok('snps' in J("(FXCAT.find(x=>x[0]==='Pitch & voice')||[0,[]])[1]"), "in the browser under 'Pitch & voice', beside Cortex")
    R("selT=S.tracks[0].id;runCommand('fx.snps.add')")
    ok(J("S.tracks[0].fx.slice(-1)[0].type") == 'snps', 'the command fx.snps.add puts one on the selected track')
    R("window.PF=S.tracks[0].fx.slice(-1)[0]")
    P = J("PF.p"); D = J("FXDEF.snps.p"); bad = []
    for k, (lo, hi, d) in NUMS.items():
        if k not in D or D[k][0] != lo or D[k][1] != hi or D[k][2] != d or P.get(k) != d: bad.append((k, D.get(k), P.get(k)))
    if P.get('m') != 'proxima': bad.append(('m', P.get('m')))
    ok(not bad, 'every id with its range and default; model Proxima Centauri', bad[:6])
    ok(J("fxLat(PF,48000)") == 367 and J("fxLat(PF,44100)") == 340 and J("fxLat(Object.assign({},PF,{on:false}),48000)") == 0, 'fxLat = the engine delay (367 at 48 kHz, 340 at 44.1 kHz, 0 when off)', [J("fxLat(PF,48000)"), J("fxLat(PF,44100)")])
    R(STUB + "NBE.on=true;NBE.ready=true")
    M = J("nbFx(S.tracks[0].fx).find(x=>x.type==='snps')")
    miss = [k for k in list(NUMS) + ['m'] if k not in (M or {}).get('p', {})]
    ok(M and not miss, 'every id and the model reach the engine message (nbFx)', miss[:6])
    R("PF.p.m='drums';PF.p.s1=1.5;changed(false)")
    M = J("nbScene(true).scene.nodes[0].fx.find(x=>x.type==='snps').p")
    ok(M['m'] == 'drums' and M['s1'] == 1.5, 'a model switch and a Shape move reach the scene')
    pre = J("Object.keys(FXPRE.snps)")
    ok(len(pre) == 9, 'default and eight presets', pre)
    R("PF.p.mix=37;changed(false)"); want = J("PF.p")
    r = R("""(async()=>{const p={id:'snptest',name:'snp',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'snp.421'));const f=K.project.tracks[0].fx.find(x=>x.type==='snps');return f?f.p:null})()""")
    diff = [k for k in want if json.dumps(want[k]) != json.dumps((r or {}).get(k))]
    ok(r and not diff, 'saved as .421 and reopened: every value comes back', diff[:6])
    R("PF.p.mix=100;PF.p.m='proxima';PF.p.s1=0;changed(false)")
    # a fake engine report: running, delay 7.6 ms, eight numbers, sixteen bands
    rep = [1, 1, -18, -14, 7.6, 8, 0, 1, 1.2, -0.7, 0.4, -1.6, 0.2, 0.9, -0.3, 0.1] + [-20 - 3 * b for b in range(16)] + [0] * 32
    R("UI.snpEng=true;phyFeed(String(PF.id)," + json.dumps(rep) + ",64,'snps');renderFx()"); pg.wait_for_timeout(900)
    px = J("""(()=>{const c=document.createElement('canvas');c.width=600;c.height=260;const g=c.getContext('2d');snpPaint(g,600,260,PF,""" + json.dumps(rep) + """);
      const d=g.getImageData(0,0,600,260).data;let n=0;for(let i=0;i<d.length;i+=4)if(d[i]+d[i+1]+d[i+2]>200)n++;return n})()""")
    ok(px > 400, 'the picture draws (neurons, synapses, dot, spectrum)', px)
    os.makedirs(OUT, exist_ok=True)
    pg.set_viewport_size({'width': 2200, 'height': 1000}); pg.wait_for_timeout(700)
    try:
        bb = pg.evaluate("()=>{const d=[...document.querySelectorAll('#fxin .dev')].find(x=>x.querySelector('.phdev, [data-pht]')||/Synapse/.test(x.textContent));if(!d)return null;d.scrollIntoView({inline:'end'});const r=d.getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
        pg.wait_for_timeout(400)
        bb = pg.evaluate("()=>{const d=[...document.querySelectorAll('#fxin .dev')].find(x=>/Synapse/.test(x.textContent));const r=d.getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
        pg.screenshot(path=os.path.join(OUT, 'synapse-panel.png'), clip={'x': max(0, bb[0] - 4), 'y': max(0, bb[1] - 4), 'width': min(bb[2] + 8, 2200 - max(0, bb[0] - 4)), 'height': bb[3] + 8})
        ok(True, 'screenshot of the panel: ' + os.path.join(OUT, 'synapse-panel.png'))
    except Exception as e:
        ok(False, 'screenshot of the panel', str(e)[:200])
    pg.screenshot(path=os.path.join(OUT, 'synapse-window.png'))
    # repaint only on change: two frames with nothing new reuse the cached picture
    k1 = J("(()=>{const c=PHY.cache.get(PF);return c?c.k:null})()"); pg.wait_for_timeout(400); k2 = J("(()=>{const c=PHY.cache.get(PF);return c?c.k:null})()")
    ok(k1 and k1 == k2, 'no repaint while nothing changes (one cached picture)')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
