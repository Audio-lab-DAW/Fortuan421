"""Task MLT (19 Dec 2026): Monolith ('mlth'), the modeling synth, in the page. A Monolith track renders sound with no NaN in the web
engine (every object and routing), the panel has the picture on the left and the Exciter / Resonators / Bands / Mix tabs with the
presets at the top, choosing a template fills in the bands and turning a band makes it Custom, a held key plays live and feeds the
picture, and UI.mltOn=false makes the web engine silent. Saves a picture of the device for the thread.
Measured in headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskMLT.py [index.html] [shot.png]"""
# for: task MLT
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
      S.tracks.length=0;S.bpm=120;const t=mkTrack('inst','mlth','Monolith');t.vol=1;t.clips=[{id:'c1',start:0,len:8,off:0,name:'M',notes:[{p:57,s:0,l:1,v:.9},{p:64,s:1,l:1,v:.8}]}];S.tracks.push(t);selT=t.id;changed(true);renderFx();ensureCtx();await ctx.resume();syncGraph();await w(300);
      const st=x=>{let m=0,nan=false,e=0;for(let i=0;i<x.length;i++){const v=x[i];if(!isFinite(v))nan=true;else{m=Math.max(m,Math.abs(v));e+=v*v}}return{pk:+m.toFixed(4),rms:+Math.sqrt(e/x.length).toFixed(4),nan}};
      const out={obj:{}};const ro=['Parallel','Modal into Object','Object into Modal'];let i=0;
      for(const o of['String','Tube','Plate','Membrane','Box','Spring']){t.inst.otype=o;t.inst.route=ro[i++%3];changed(true);const a=await renderMix(48000,0,3,0,false,null,false);out.obj[o+' / '+t.inst.route]=st(a.getChannelData(0))}
      t.inst.otype='Plate';t.inst.route='Parallel';changed(true);
      UI.mltOn=false;changed(true);out.off=st((await renderMix(48000,0,2,0,false,null,false)).getChannelData(0));UI.mltOn=true;changed(true);
      renderFx();await w(200);const D=document.querySelector('#fxin .phid');out.panel=!!D;out.tabs=[...(D?D.querySelectorAll('[data-phtab]'):[])].map(x=>x.textContent);
      const cv=D&&D.querySelector('canvas.phiviz'),body=D&&D.querySelector('.phibody');out.left=!!(cv&&body&&cv.getBoundingClientRect().right<=body.getBoundingClientRect().left+2);
      const pr=D&&D.querySelector('.dspr');out.presetRow=!!pr&&!!body&&pr.getBoundingClientRect().top<=body.getBoundingClientRect().top+40;out.presets=Object.keys(IPRE.mlth[0]).length;
      /* a template fills the bands; a band knob makes it Custom */
      const sel=D.querySelector('select[data-phs="mtpl"]');sel.value='Bells';sel.dispatchEvent(new Event('change',{bubbles:true}));await w(100);out.bells=[t.inst.mtpl,t.inst.r1,t.inst.r2,t.inst.g2];
      t.inst.r3=1.25;changed(false);out.custom=t.inst.mtpl;
      t.inst.mtpl='Metal bar';Object.assign(t.inst,mltFill({mtpl:'Metal bar'}));changed(true);renderFx();await w(200);
      /* live: a held key sounds and feeds the picture */
      const h=voiceOn(t,57,.9);await w(30);const an=ctx.createAnalyser();an.fftSize=2048;for(const x of MLTS.get(ctx).values())x.out.connect(an);const buf=new Float32Array(2048);await w(80);an.getFloatTimeDomainData(buf);out.live=st(buf).pk;
      await w(300);const s0=PHYI.st.get(String(t.id));out.rep=!!s0&&performance.now()-s0.at<800;out.rep0=s0?s0.v[0]:-1;
      return JSON.stringify(out)})()"""))
    for m, v in r['obj'].items():
        ok(not v['nan'] and v['pk'] > 0.01 and v['pk'] <= 1, 'renders sound with no NaN: ' + m, v)
    ok(r['off']['pk'] < 1e-6, 'UI.mltOn=false: the web engine is silent', r['off'])
    ok(r['panel'] and r['tabs'] == ['Exciter', 'Resonators', 'Bands', 'Mix'], 'the panel and its tabs', r['tabs'])
    ok(r['left'], 'the picture is left of the parameters')
    ok(r['presetRow'], 'the preset row sits at the top of the parameter side')
    ok(r['presets'] >= 17, 'Default + 16 presets', r['presets'])
    ok(r['bells'] == ['Bells', 0.5, 1, 100], 'choosing Bells fills in its bands', r['bells'])
    ok(r['custom'] == 'Custom', 'turning a band makes the template Custom', r['custom'])
    ok(r['live'] > 1e-3, 'a held key sounds live', r['live'])
    ok(r['rep'] and r['rep0'] >= 1, 'a held key feeds the picture', [r['rep'], r['rep0']])
    if SHOT:
        pg.wait_for_timeout(300); el = pg.query_selector('#fxin .phid')
        if el: el.screenshot(path=SHOT)
        for k in range(1, 4):
            try:
                pg.click('#fxin .phid [data-phtab="%d"]' % k); pg.wait_for_timeout(200)
                if el: el.screenshot(path=SHOT.replace('.png', '-tab%d.png' % k))
            except Exception as e: print('shot', e)
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('taskMLT: %d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
