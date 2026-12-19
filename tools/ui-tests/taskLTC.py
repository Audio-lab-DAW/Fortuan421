"""Task LTC (19 Dec 2026): Lattice ('latt'), the mass-spring surface, in the page. A Lattice track renders sound with no NaN in the web
engine (every shape, edge, rattle type and exciter), the panel has the picture on the left and the Surface / Playing / Voice tabs with
the presets at the top, a held key plays live and feeds the picture, the effect version rings a track's sound and feeds its picture,
both have a dial-box line, and UI.latOn=false makes the web engine silent. Saves pictures of the device for the thread.
Measured in headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskLTC.py [index.html] [shot.png]"""
# for: task LTC
import sys, os, json
from playwright.sync_api import sync_playwright
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
SHOT = sys.argv[2] if len(sys.argv) > 2 else ''
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info)
    else: FAIL.append(m); print('FAIL ', m, info)
src = open(IDX, encoding='utf-8').read()
with sync_playwright() as p:
    kw = {"executable_path": "/usr/bin/google-chrome"} if os.path.exists("/usr/bin/google-chrome") and not os.environ.get("CI") else {}
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"], **kw)
    pg = b.new_page(viewport={"width": 2000, "height": 1000}); errs = []
    pg.on("pageerror", lambda e: errs.append(str(e)[:300]))
    pg.route("https://app.test/**", lambda r: r.fulfill(body=src, content_type="text/html"))
    pg.goto("https://app.test/"); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000); pg.wait_for_timeout(3000)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    r = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));try{if(play.on)stop()}catch(e){}
      S.tracks.length=0;S.bpm=120;const t=mkTrack('inst','latt','Lattice');t.vol=1;t.clips=[{id:'c1',start:0,len:8,off:0,name:'L',notes:[{p:45,s:0,l:1,v:.9},{p:52,s:1,l:1,v:.8}]}];S.tracks.push(t);selT=t.id;changed(true);renderFx();ensureCtx();await ctx.resume();syncGraph();await w(300);
      const st=x=>{let m=0,nan=false,e=0;for(let i=0;i<x.length;i++){const v=x[i];if(!isFinite(v))nan=true;else{m=Math.max(m,Math.abs(v));e+=v*v}}return{pk:+m.toFixed(4),rms:+Math.sqrt(e/x.length).toFixed(4),nan}};
      const out={sc:{}};const E=['Fixed','Free','Clamped one side'],RT=['Snare wires','Loose plate','Sitar buzz','Chain'],X=['Mallet','Pluck','Bow','Mallet'];let i=0;
      for(const s of['Square','Rectangle 2:1','Circle','String (1D)']){Object.assign(t.inst,{gshape:s,edge:E[i%3],rtype:RT[i],rattle:40,exc:X[i]});i++;changed(true);
        const a=await renderMix(48000,0,3,0,false,null,false);out.sc[s+' / '+t.inst.edge+' / '+t.inst.rtype+' / '+t.inst.exc]=st(a.getChannelData(0))}
      Object.assign(t.inst,{gshape:'Square',edge:'Fixed',rattle:0,exc:'Mallet'});changed(true);
      UI.latOn=false;changed(true);out.off=st((await renderMix(48000,0,2,0,false,null,false)).getChannelData(0));UI.latOn=true;changed(true);
      renderFx();await w(200);const D=document.querySelector('#fxin .phid');out.panel=!!D;out.tabs=[...(D?D.querySelectorAll('[data-phtab]'):[])].map(x=>x.textContent);
      const cv=D&&D.querySelector('canvas.phiviz'),body=D&&D.querySelector('.phibody');out.left=!!(cv&&body&&cv.getBoundingClientRect().right<=body.getBoundingClientRect().left+2);
      const pr=D&&D.querySelector('.dspr');out.presetRow=!!pr&&!!body&&pr.getBoundingClientRect().top<=body.getBoundingClientRect().top+40;out.presets=Object.keys(IPRE.latt[0]).length;
      out.dbx=[DBX.T['i:latt'],DBX.T.latt];
      /* live: a held key sounds and feeds the picture */
      const h=voiceOn(t,45,.9);await w(30);const an=ctx.createAnalyser();an.fftSize=2048;for(const x of LATS.get(ctx).values())x.out.connect(an);const buf=new Float32Array(2048);await w(80);an.getFloatTimeDomainData(buf);out.live=st(buf).pk;
      await w(300);const s0=PHYI.st.get(String(t.id));out.rep=!!s0&&performance.now()-s0.at<800;out.rep0=s0?s0.v[0]:-1;
      return JSON.stringify(out)})()"""))
    for m, v in r['sc'].items():
        ok(not v['nan'] and v['pk'] > 0.005 and v['pk'] <= 1, 'renders sound with no NaN: ' + m, v)
    ok(r['off']['pk'] < 1e-6, 'UI.latOn=false: the web engine is silent', r['off'])
    ok(r['panel'] and r['tabs'] == ['Surface', 'Playing', 'Voice'], 'the panel and its tabs', r['tabs'])
    ok(r['left'], 'the picture is left of the parameters')
    ok(r['presetRow'], 'the preset row sits at the top of the parameter side')
    ok(r['presets'] >= 13, 'Default + 12 instrument presets', r['presets'])
    ok(r['dbx'] == ['tens|loss,gain', 'tens|loss,mix'], 'dial-box lines for the instrument and the effect', r['dbx'])
    ok(r['live'] > 1e-3, 'a held key sounds live', r['live'])
    ok(r['rep'] and r['rep0'] >= 1, 'a held key feeds the picture', [r['rep'], r['rep0']])
    if SHOT:
        pg.wait_for_timeout(300); el = pg.query_selector('#fxin .phid')
        if el: el.screenshot(path=SHOT)
        for k in range(1, 3):
            try:
                pg.click('#fxin .phid [data-phtab="%d"]' % k); pg.wait_for_timeout(200)
                if el: el.screenshot(path=SHOT.replace('.png', '-tab%d.png' % k))
            except Exception as e: print('shot', e)
    # the effect: a drum track's sound rings the surface
    e = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));
      S.tracks.length=0;const t=mkTrack('inst','kick','Hits');t.vol=1;t.clips=[{id:'c2',start:0,len:8,off:0,name:'H',notes:[{p:40,s:0,l:.1,v:1},{p:40,s:2,l:.1,v:1}]}];S.tracks.push(t);
      const f=mkFx('latt');t.fx=[f];selT=t.id;changed(true);renderFx();await w(300);const out={};out.fx=!!FXDEF.latt;
      const st=x=>{let m=0,nan=false;for(let i=0;i<x.length;i++){const v=x[i];if(!isFinite(v))nan=true;else m=Math.max(m,Math.abs(v))}return{pk:+m.toFixed(4),nan}};
      const tail=(a)=>{const d=a.getChannelData(0);return st(d.subarray(Math.round(.6*48000),Math.round(1.9*48000)))};
      out.on=tail(await renderMix(48000,0,2,0,false,null,false));f.on=false;changed(true);out.byp=tail(await renderMix(48000,0,2,0,false,null,false));f.on=true;changed(true);
      const D=document.querySelector('#fxin .phdev');out.panel=!!D;out.secs=[...(D?D.querySelectorAll('.phs .phh'):[])].map(x=>x.textContent);
      f.p.ksrc='Song key';f.p.knote='E2';changed(false);const k=ftcKey();out.sk=[PHYK.notes.indexOf(f.p.knote)%12,((k.root|0)%12+12)%12,f.p.knote.replace(/[^0-9-]/g,'')];f.p.ksrc='Fixed';f.p.knote='C3';changed(true);
      ensureCtx();await ctx.resume();syncGraph();try{play.on||togglePlay()}catch(e){}await w(1200);out.rep=!!PHY.st.get(String(f.id));try{stop()}catch(e){}
      return JSON.stringify(out)})()"""))
    ok(e['fx'] and e['panel'], 'Lattice is a track effect with its panel', e['secs'])
    ok(not e['on']['nan'] and e['on']['pk'] > e['byp']['pk'] * 1.5 + 1e-4, 'the effect rings after the hit has gone', [e['on'], e['byp']])
    ok(e['rep'], 'the effect feeds its picture while playing')
    ok(e['sk'][0] == e['sk'][1] and e['sk'][2] == '2', 'Pitch from Song key: Note becomes the key note in its own octave', e['sk'])
    ok('Pitch' in e['secs'], 'the effect has a Pitch box (Fixed, Song key, MIDI track)', e['secs'])
    if SHOT:
        el = pg.query_selector('#fxin .phdev')
        if el: el.screenshot(path=SHOT.replace('.png', '-fx.png'))
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('taskLTC: %d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
