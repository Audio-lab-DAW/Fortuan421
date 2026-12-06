#!/usr/bin/env python3
# for: task BH4
"""Task BH4 P5: Black Hole's presets (docs/black-hole-presets.json), Key track (Trigger = Sidechain), Hawking to (To output 2), the
   display report only while shown, BH1 run 5's defaults. Stand-in 421Thalamus at 2194x1139 points (1.75x): every preset is in the
   menu and applies (State B too); Key track writes f.p.src and the engine message carries it; Hawking to adds the scene input
   {from, dev}; dshow follows the display; everything saves and reopens; screenshots dark and Light; no console errors.
   python3 tools/ui-tests/taskBH4_5.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.BHC=[];const BHAPI={live(){},cmd(c,o){BHC.push([c,o]);return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){BHC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=BHAPI;"""
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
PJ = json.load(open(os.path.join(ROOT, 'docs', 'black-hole-presets.json'), encoding='utf-8'))
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139})
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': [], 'fx': [{'type': 'bhole'}]},
                                                     {'name': 'Kick', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R("selT=S.tracks[0].id;renderFx();window.BHF=S.tracks[0].fx.find(f=>f.type==='bhole')"); pg.wait_for_timeout(400)
    ok(J("[BH4.p.shift[2],BH4.p.bend[2],BH4.p.pfade[2],BHF.p.shift,BHF.p.bend,BHF.p.pfade]") == [12, 1, 13.6, 12, 1, 13.6], "BH1 run 5's defaults: Redshift 12, Bend 1.0, Fade 13.6 dB")
    names = J("Object.values(FXPRE.bhole).map(v=>v[0])")
    want = ['Starting points|' + p['name'] for p in PJ['presets']]
    ok(all(w in names for w in want) and 'Basics|Default' in names, 'the twelve presets and Default are in the preset menu', [w for w in want if w not in names][:3])
    opts = J("[...document.querySelectorAll('#fxin .bhdev select[data-x=pre] option')].map(o=>[o.textContent,o.title])")
    ok(len(opts) >= 13 and all(o[1] for o in opts), "the device's preset menu lists them, each with a plain tooltip", opts[:2])
    # apply each preset through the menu's own path: every value of the json lands, State B too
    bad = []
    for P in PJ['presets']:
        slug = J("Object.keys(FXPRE.bhole).find(k=>FXPRE.bhole[k][0]===%s)" % json.dumps('Starting points|' + P['name']))
        R("(()=>{const s=document.querySelector('#fxin .bhdev select[data-x=pre]');s.value=%s;s.dispatchEvent(new Event('change',{bubbles:true}))})()" % json.dumps(slug))
        pg.wait_for_timeout(40)
        got = J("S.tracks[0].fx.find(f=>f.type==='bhole').p")
        for k, v in P['p'].items():
            g = got.get(k)
            if k == 'b':
                if json.dumps({a: (bool(c) if a in ('blue', 'hout', 'shold', 'smute') else c) for a, c in v.items()}, sort_keys=True) != json.dumps(g, sort_keys=True): bad.append((P['name'], k))
            elif isinstance(v, (int, float)) and isinstance(g, bool): 
                if bool(v) != g: bad.append((P['name'], k))
            elif g != v: bad.append((P['name'], k, v, g))
    ok(not bad, 'every preset applies every value of docs/black-hole-presets.json, State B included', bad[:4])
    R("window.BHF=S.tracks[0].fx.find(f=>f.type==='bhole');selT=S.tracks[0].id;renderFx()"); pg.wait_for_timeout(200)
    # Key track: hidden until Trigger is Sidechain; the picker writes f.p.src
    hid = J("(()=>{const b=document.querySelector('#fxin .bhdev [data-bk=src]');return b?[b.hidden,!!b.closest('.bhs[data-s=Horizon]')]:null})()")
    R("BHF.p.trig='Onsets';renderFx()"); pg.wait_for_timeout(150)
    h1 = J("document.querySelector('#fxin .bhdev [data-bk=src]').hidden")
    R("BHF.p.trig='Sidechain';renderFx()"); pg.wait_for_timeout(150)
    h2 = J("document.querySelector('#fxin .bhdev [data-bk=src]').hidden")
    ok(hid and hid[1] and h1 and not h2, 'Key track sits in Horizon and shows only with Trigger Sidechain', (hid, h1, h2))
    R("document.querySelector('#fxin .bhdev [data-nact=src]').click()"); pg.wait_for_timeout(200)
    menu = J("[...document.querySelectorAll('#ctxm button[data-i]')].map(b=>b.textContent)")
    ok(any('Kick' in m for m in menu) and not any(m.strip().startswith('Pad') for m in menu), 'the key picker lists the other tracks, not its own', menu[:4])
    R("(()=>{const b=[...document.querySelectorAll('#ctxm button[data-i]')].find(b=>/Kick/.test(b.textContent));b.click()})()"); pg.wait_for_timeout(200)
    kid = J("String(S.tracks[1].id)")
    ok(J("S.tracks[0].fx.find(f=>f.type==='bhole').p.src") == kid and 'Kick' in J("document.querySelector('#fxin .bhdev [data-bk=src]').textContent"), 'choosing Kick stores it as the key and the button says so')
    R(STUB + "NBE.on=true;NBE.ready=true"); pg.wait_for_timeout(100)
    sc = J("nbScene().scene")
    me = [n for n in sc['nodes'] if n['id'] == J("String(S.tracks[0].id)")][0]
    bp = [x for x in me['fx'] if x['type'] == 'bhole'][0]['p']
    ok(bp.get('src') == kid and bp.get('trig') == 'Sidechain', 'the engine message carries the key track (p.src, Trigger Sidechain)')
    # Hawking to
    R("BHF.p.hout=true;renderFx()"); pg.wait_for_timeout(150)
    ok(not J("document.querySelector('#fxin .bhdev [data-bk=hto]').hidden") and J("!!document.querySelector('#fxin .bhdev .bhs[data-s=Hawking] [data-bk=hto]')"), 'Hawking to shows in Hawking with To output 2 on')
    R("document.querySelector('#fxin .bhdev [data-nact=hto]').click()"); pg.wait_for_timeout(200)
    R("(()=>{const b=[...document.querySelectorAll('#ctxm button[data-i]')].find(b=>/new return/i.test(b.textContent));b.click()})()"); pg.wait_for_timeout(300)
    ret = J("(()=>{const r=S.tracks.find(t=>t.kind==='return'&&t.name==='Hawking');return r?String(r.id):null})()")
    ok(ret and J("S.tracks[0].fx.find(f=>f.type==='bhole').p.hto") == ret, "'A new return track' makes Hawking and points the radiation there", ret)
    sc = J("nbScene().scene"); fid = J("S.tracks[0].fx.find(f=>f.type==='bhole').id")
    inp = sc['inputs'].get(ret, [])
    ok({'from': J("String(S.tracks[0].id)"), 'dev': fid} in inp, 'the scene gives that track the input {from, dev} (second output)', inp)
    R("BHF.p.hout=false"); sc = J("nbScene().scene")
    ok(not any('dev' in c for c in sc['inputs'].get(ret, [])), 'To output 2 off: no second-output input')
    R("BHF.p.hout=true;selT=S.tracks[0].id;renderFx()"); pg.wait_for_timeout(300)
    R("drawViz()"); pg.wait_for_timeout(100)
    d1 = J("nbFx(S.tracks[0].fx).find(x=>x.type==='bhole').p.dshow")
    R("selT=S.tracks[1].id;renderFx()"); pg.wait_for_timeout(200)
    d0 = J("nbFx(S.tracks[0].fx).find(x=>x.type==='bhole').p.dshow")
    ok(d1 == 1 and d0 == 0, 'dshow is 1 while the display is shown, 0 when another track is shown', (d1, d0))
    R("selT=S.tracks[0].id;renderFx()"); pg.wait_for_timeout(300)
    # saved and reopened
    want = J("S.tracks[0].fx.find(f=>f.type==='bhole').p")
    r = R("""(async()=>{const p={id:'bh5test',name:'bh5',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'bh5.421'));const f=K.project.tracks[0].fx.find(x=>x.type==='bhole');return f?f.p:null})()""")
    diff = [k for k in want if json.dumps(want[k], sort_keys=True) != json.dumps((r or {}).get(k), sort_keys=True)]
    ok(r and not diff and r.get('src') == kid and r.get('hto') == ret, 'saved as .421 and reopened: preset values, key track and Hawking to come back', diff[:6])
    miss = [k for k in J("Object.keys(BH4.p).concat(Object.keys(BH4.init))") if k not in bp]
    ok(not miss, 'every contract id still reaches the engine message', miss[:6])
    R("document.querySelector('#fxin .bhdev').scrollIntoView({inline:'end'})"); pg.wait_for_timeout(300)
    pg.screenshot(path=os.path.join(OUT, 'taskBH4_5_dark.png'))
    R("bhFoldSet('Hawking',false);bhFoldSet('Horizon',true);renderFx()"); pg.wait_for_timeout(200)
    R("document.querySelector('#fxin .bhdev').scrollIntoView({inline:'end'})"); pg.wait_for_timeout(200)
    ok(J("(()=>{const b=document.querySelector('#fxin .bhdev [data-bk=hto]');return!!b&&!b.hidden&&/To: Hawking/.test(b.textContent)&&b.getBoundingClientRect().width>0})()"), "Hawking to names its track on the open Hawking section")
    R("(()=>{try{tmApply('chart')}catch(e){}})()"); pg.wait_for_timeout(400)
    pg.screenshot(path=os.path.join(OUT, 'taskBH4_5_light.png'))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
