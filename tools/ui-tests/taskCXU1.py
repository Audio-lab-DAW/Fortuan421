"""Task CX-U1 (15 Dec 2026, Ilja): the Cortex device panel. It is in the browser's Voice group, can be added as an instrument (MIDI track) and as
an effect (audio track), shows the picture left and tabs right with the presets row, says plainly that its engine is not ready (no fake sound),
keeps its values and its models in a saved project, lists model groups, and lights up as ready when the engine answers 'caps' with cortex.
Measured in headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskCXU1.py [index.html]"""
# for: task CX-U1
import sys, os, json
from playwright.sync_api import sync_playwright
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info)
    else: FAIL.append(m); print('FAIL ', m, info)
src = open(IDX, encoding='utf-8').read()
with sync_playwright() as p:
    kw = {"executable_path": "/usr/bin/google-chrome"} if os.path.exists("/usr/bin/google-chrome") and not os.environ.get("CI") else {}
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"], **kw)
    pg = b.new_page(viewport={"width": 3000, "height": 1000}); errs = []
    pg.on("pageerror", lambda e: errs.append(str(e)[:300]))
    pg.route("https://app.test/**", lambda r: r.fulfill(body=src, content_type="text/html"))
    pg.goto("https://app.test/"); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000); pg.wait_for_timeout(3000)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    r = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));try{if(play.on)stop()}catch(e){}
      S.tracks.length=0;S.bpm=120;const t=mkTrack('inst','cortex','Cx');t.vol=1;t.clips=[{id:'c1',start:0,len:4,off:0,name:'Cx',notes:[0,1,2,3].map(s=>({p:60,s,l:.5,v:1}))}];S.tracks.push(t);selT=t.id;changed(true);renderFx();await w(600);
      const d=fxin.querySelector('.dev.idev.phid');
      const inst={has:!!d,tabs:d?[...d.querySelectorAll('[data-phtab]')].map(x=>x.textContent):[],side:!!(d&&d.querySelector('.phibody.spside')),cv:!!(d&&d.querySelector('canvas.phiviz')),
        kn:d?d.querySelectorAll('.phik .kn').length:0,sels:d?[...d.querySelectorAll('select[data-phs]')].map(x=>x.dataset.phs):[],
        groups:d?[...d.querySelectorAll('select[data-phs=ma] optgroup')].map(x=>x.label):[],train:!!(d&&d.querySelector('.crxtr .crxst')),trainDis:d?[...d.querySelectorAll('.crxtr button')].every(b=>b.disabled):false,
        out:d?[...d.querySelectorAll('[data-ps=glob] [data-bk]')].map(x=>x.dataset.bk).concat(d.querySelectorAll('[data-ps=glob] .kn').length>=2?['mix','level']:[]):[]};
      const brow=IBG.find(g=>g[0]==='Voice'),phy=IBG.find(g=>g[0]==='Physical');
      const lanes=paEnum().filter(e=>e.id.indexOf('c:'+t.id+':cx:')===0).length;
      const ready0=CRX_HOOKS.ready();
      const m=await (async()=>{try{return await renderMix(48000,0,2,0,false,null,false)}catch(e){return null}})();let pk=0;if(m){for(const v of m.getChannelData(0))pk=Math.max(pk,Math.abs(v))}
      t.inst.ma='psy-bass';t.inst.mb='proxima-beam';t.inst.morph=40;t.inst.low='On';t.inst.oct=-1;CRX_HOOKS.store('mine-1',{name:'My cello',g:'Mine'});changed(true);
      const js=JSON.parse(JSON.stringify(S));const t2=js.tracks.find(x=>x.id===t.id);
      return JSON.stringify({inst,vox:brow&&brow[2].includes('cortex'),notPhy:!(phy&&phy[2].includes('cortex')),lanes,ready0,pk,saved:[t2.inst.ma,t2.inst.mb,t2.inst.morph,t2.inst.low,t2.inst.oct,js.crxModels&&js.crxModels['mine-1']&&js.crxModels['mine-1'].name],
        desc:FXDESC.cortex,def:!!FXDEF.cortex,pre:Object.keys(FXPRE.cortex?FXPRE.cortex:{}).length})})()"""))
    i = r['inst']
    ok(i['has'] and i['cv'] and i['side'], 'instrument panel: picture left, parameters right', i['has'])
    ok(i['tabs'] == ['Sound', 'Playing', 'Layers', 'Map', 'Train'], 'tabs on top (task CXL: Input and Performer became Playing)', i['tabs'])
    ok(i['kn'] >= 20 and 'ma' in i['sels'] and 'src' in i['sels'] and 'lat' in i['sels'] and 'low' in i['sels'], 'knobs and switches (model, input, latency, low notes)', [i['kn'], i['sels']])
    ok(i['groups'][:2] == ['Our devices', 'Shipped'], 'model menu groups (task CXS adds Real instruments after them)', i['groups'])
    ok(i['train'] and i['trainDis'], 'Train page shell, nothing active', i['train'])
    ok(set(i['out']) >= {'mix', 'level'}, 'output box holds Mix and Level (task CXL: the input menu sits with Tracking)', i['out'])
    ok(r['vox'] and r['notPhy'], 'listed under Voice in the instrument browser, not Physical')
    ok(r['lanes'] >= 25, 'parameters are automatable', r['lanes'])
    ok(r['ready0'] is False and r['pk'] < 1e-6, 'engine not ready: no sound, no fake sound', [r['ready0'], r['pk']])
    ok(r['saved'] == ['psy-bass', 'proxima-beam', 40, 'On', -1, 'My cello'], 'values and models save with the project', r['saved'])
    ok(r['def'] and 'not built yet' not in r['desc'] and '421Thalamus' in r['desc'], 'device description names 421Thalamus, no engine-not-built text', r['desc'])
    # the picture says the engine is not ready; then ready when the engine answers caps with cortex
    pg.wait_for_timeout(500)
    a = R("(()=>{const c=fxin.querySelector('canvas.phiviz');return c?c.toDataURL().length:0})()")
    R("(()=>{UI.crxEng=true;renderFx();return 1})()"); pg.wait_for_timeout(800)
    bb = R("(()=>{const c=fxin.querySelector('canvas.phiviz');return c?c.toDataURL().length:0})()")
    ok(a > 1000 and bb > 1000 and a != bb, 'the picture changes when the engine is ready', [a, bb])
    # effect on an audio track, with its tabs-less sections and Cortex's own presets
    e = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));UI.crxEng=false;S.tracks.length=0;const t=mkTrack('audio',null,'Au');t.fx=[mkFx('cortex')];S.tracks.push(t);selT=t.id;changed(true);renderFx();await w(600);
      const d=fxin.querySelector('.dev[data-d=fx]');return JSON.stringify({has:!!d,sec:d?[...d.querySelectorAll('.phs>.phh')].map(x=>x.textContent):[],kn:d?d.querySelectorAll('.kn').length:0,src:t.fx[0].p.src,cv:!!(d&&d.querySelector('canvas'))})})()"""))
    ok(e['has'] and e['cv'] and e['kn'] >= 20 and e['src'] == 'Audio', 'effect panel on an audio track (Input = Audio)', [e['kn'], e['src']])
    ok('Model' in e['sec'] and 'Train' not in e['sec'], 'effect sections without Train', e['sec'])
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('taskCXU1: %d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
