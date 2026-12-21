"""Task PNO (21 Dec 2026): the Piano ('pno'), the modelled acoustic piano, in the page. The panel has the picture on the left and the
Piano / Strings / Body / Output tabs with the presets at the top, Hammer noise and Key noise on the first tab, Default + 8 tailored
presets that differ where they should, the web engine stays silent (the Piano is 421Thalamus's), and the picture paints a report
(held keys, ringing strings, pedal). Saves a picture of the device for the thread. Measured in headless Chromium in the cloud.
  python3 tools/ui-tests/taskPNO.py [index.html] [shot.png]"""
# for: task PNO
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
      S.tracks.length=0;S.bpm=120;const t=mkTrack('inst','pno','Piano');t.vol=1;t.clips=[{id:'c1',start:0,len:8,off:0,name:'P',notes:[{p:60,s:0,l:1,v:.8},{p:64,s:0,l:1,v:.8}]}];S.tracks.push(t);selT=t.id;changed(true);renderFx();await w(300);
      const out={};out.name=PRESETS.pno&&PRESETS.pno.name;out.def=[t.inst.hnoise,t.inst.knoise,t.inst.size,t.inst.view];
      const P=IPRE.pno[0];out.presets=Object.values(P).map(x=>x.n);const get=n=>{const k=Object.keys(P).find(k=>P[k].n===n);return k?IPRE.pno[1](k):null};
      const ht=get('Honky-tonk'),fe=get('Felt Piano'),cg=get('Concert Grand'),up=get('Upright Piano');out.diff=[ht&&ht.unison,fe&&fe.felt,cg&&cg.size,up&&up.size,fe&&fe.knoise];
      try{ensureCtx();await ctx.resume();syncGraph();const a=await renderMix(48000,0,2,0,false,null,false);let m=0;const d=a.getChannelData(0);for(let i=0;i<d.length;i++)m=Math.max(m,Math.abs(d[i]));out.web=m}catch(e){out.web='err '+e}
      renderFx();await w(200);const D=document.querySelector('#fxin .phid');out.panel=!!D;out.tabs=[...(D?D.querySelectorAll('[data-phtab]'):[])].map(x=>x.textContent);
      const pg0=D&&D.querySelector('.phipg.on');out.tab0=[...(pg0?pg0.querySelectorAll('.kn'):[])].map(x=>(x.textContent||'').trim().split('\\n')[0]).join('|');
      const cv=D&&D.querySelector('canvas.phiviz'),body=D&&D.querySelector('.phibody');out.left=!!(cv&&body&&cv.getBoundingClientRect().right<=body.getBoundingClientRect().left+2);
      const pr=D&&D.querySelector('.dspr');out.presetRow=!!pr&&!!body&&pr.getBoundingClientRect().top<=body.getBoundingClientRect().top+40;
      /* a report as 421Thalamus sends it: C major held with the pedal down, a few keys still ringing */
      const v=new Float32Array(64);v[0]=5;v[1]=1;v[3]=.8;v[5]=64;v[6]=.8;const lv=new Array(88).fill(0);for(const k of[60,64,67])lv[k-21]=180;for(const k of[36,48,72])lv[k-21]=55;for(let i=0;i<44;i++)v[8+i]=lv[2*i]*256+lv[2*i+1];
      const before=cv.toDataURL();PHYI.st.set(String(t.id),{v,seq:1,at:performance.now()});const _n=phyNative;phyNative=()=>true;cv._phk='';phiTick();out.painted=cv.toDataURL()!==before;
      return JSON.stringify(out)})()"""))
    ok(r['name'] == 'Piano', 'the Piano is an instrument', r['name'])
    ok(r['def'] == [30, 22, 100, 'Player'], 'a new Piano is the Concert Grand', r['def'])
    ok(len(r['presets']) == 9 and 'Honky-tonk' in r['presets'] and 'Felt Piano' in r['presets'], 'Default + 8 presets', r['presets'])
    ok(r['diff'] == [9, 85, 100, 15, 65], 'the presets are tailored (unison, felt, body, key noise)', r['diff'])
    ok(r['web'] == 0 or (isinstance(r['web'], float) and r['web'] < 1e-6), 'the web engine stays silent (421Thalamus plays it)', r['web'])
    ok(r['panel'] and r['tabs'] == ['Piano', 'Strings', 'Body', 'Output'], 'the panel and its tabs', r['tabs'])
    ok('Hammer noise' in r['tab0'] and 'Key noise' in r['tab0'], 'Hammer noise and Key noise on the first tab', r['tab0'])
    ok(r['left'], 'the picture is left of the parameters')
    ok(r['presetRow'], 'the preset row sits at the top of the parameter side')
    ok(r['painted'], 'the picture paints 421Thalamus\'s report')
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
print('taskPNO: %d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
