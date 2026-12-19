"""Task TPG (19 Dec 2026): Topograph ('topo'), wave terrain + scanned synthesis, in the page. A Topograph track renders sound with no
NaN in the web engine (every orbit, every terrain), the panel has the picture on the left and the Orbit / Terrain / Tone / Motion / Voice
tabs with the presets at the top, a held key plays live and feeds the picture, the picture's centre handle moves Centre X / Y, the
dial boxes follow the DBX table line, and UI.tpgOn=false makes the web engine silent. Saves pictures of the device for the thread.
Measured in headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskMLT.py [index.html] [shot.png]"""
# for: task TPG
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
      S.tracks.length=0;S.bpm=120;const t=mkTrack('inst','topo','Topograph');t.vol=1;t.clips=[{id:'c1',start:0,len:8,off:0,name:'T',notes:[{p:57,s:0,l:1,v:.9},{p:64,s:1,l:1,v:.8}]}];S.tracks.push(t);selT=t.id;changed(true);renderFx();ensureCtx();await ctx.resume();syncGraph();await w(300);
      const st=x=>{let m=0,nan=false,e=0;for(let i=0;i<x.length;i++){const v=x[i];if(!isFinite(v))nan=true;else{m=Math.max(m,Math.abs(v));e+=v*v}}return{pk:+m.toFixed(4),rms:+Math.sqrt(e/x.length).toFixed(4),nan}};
      const out={obj:{}};let i=0;
      for(const o of['Ellipse','Lissajous','Rose','Epicycle','Attractor']){t.inst.oshape=o;t.inst.ta=TPGC.TERR[i*2];t.inst.tb=TPGC.TERR[i*2+1];t.inst.morph=i*20;i++;changed(true);const a=await renderMix(48000,0,3,0,false,null,false);out.obj[o+' / '+t.inst.ta]=st(a.getChannelData(0))}
      Object.assign(t.inst,{oshape:'Ellipse',ta:'Hills',tb:'Crater',morph:0});changed(true);
      UI.tpgOn=false;changed(true);out.off=st((await renderMix(48000,0,2,0,false,null,false)).getChannelData(0));UI.tpgOn=true;changed(true);
      renderFx();await w(200);const D=document.querySelector('#fxin .phid');out.panel=!!D;out.tabs=[...(D?D.querySelectorAll('[data-phtab]'):[])].map(x=>x.textContent);
      const cv=D&&D.querySelector('canvas.phiviz'),body=D&&D.querySelector('.phibody');out.left=!!(cv&&body&&cv.getBoundingClientRect().right<=body.getBoundingClientRect().left+2);
      const pr=D&&D.querySelector('.dspr');out.presetRow=!!pr&&!!body&&pr.getBoundingClientRect().top<=body.getBoundingClientRect().top+40;out.presets=Object.keys(IPRE.topo[0]).length;
      out.dbx=typeof DBX!=='undefined'&&DBX.T&&DBX.T.topo;
      /* the dial boxes: Centre X is a main dial, Tilt plain */
      await w(400);const kn=id=>D.querySelector('.kn[data-c="fx:tp:'+id+'"]');out.lv=[kn('cx')&&typeof dbxLv==='function'?dbxLv(kn('cx')):-1,kn('tilt')&&typeof dbxLv==='function'?dbxLv(kn('tilt')):-1];
      /* the picture's centre handle: dragging it right and up moves Centre X / Y */
      out.ivt=typeof IVT==='object'&&!!IVT.reg.phi_topo;if(out.ivt){const r=cv.getBoundingClientRect(),H=IVT.reg.phi_topo(t.inst,r.width/ZOOM,r.height/ZOOM,cv),c=H.find(q=>q.id==='ctr');const x0=t.inst.cx??25,y0=t.inst.cy??-15;c.set(t.inst,c.x+20,c.y-10,20,-10);out.moved=[x0,y0,t.inst.cx,t.inst.cy];t.inst.cx=x0;t.inst.cy=y0;changed(true)}
      /* live: a held key sounds and feeds the picture */
      const h=voiceOn(t,57,.9);await w(30);const an=ctx.createAnalyser();an.fftSize=2048;for(const x of TPGS.get(ctx).values())x.out.connect(an);const buf=new Float32Array(2048);await w(80);an.getFloatTimeDomainData(buf);out.live=st(buf).pk;
      await w(300);const s0=PHYI.st.get(String(t.id));out.rep=!!s0&&performance.now()-s0.at<800;out.rep0=s0?s0.v[0]:-1;
      /* the picture's cost while live */
      const g=cv.getContext('2d'),R0=fitRect(cv);let t0=performance.now();for(let k=0;k<20;k++){PHY.reg.topo.paint(g,R0.width,R0.height,{p:t.inst,type:'topo'},s0?s0.v:null,1)}out.paintMs=+((performance.now()-t0)/20).toFixed(2);
      t0=performance.now();for(let k=0;k<20;k++){t.inst.morph=k*5;PHY.reg.topo.paint(g,R0.width,R0.height,{p:t.inst,type:'topo'},null,1)}out.paintNewMs=+((performance.now()-t0)/20).toFixed(2);t.inst.morph=0;
      await w(400);out.held=st((()=>{an.getFloatTimeDomainData(buf);return buf})()).pk;
      return JSON.stringify(out)})()"""))
    for m, v in r['obj'].items():
        ok(not v['nan'] and v['pk'] > 0.01 and v['pk'] <= 1, 'renders sound with no NaN: ' + m, v)
    ok(r['off']['pk'] < 1e-6, 'UI.tpgOn=false: the web engine is silent', r['off'])
    ok(r['panel'] and r['tabs'] == ['Orbit', 'Terrain', 'Tone', 'Motion', 'Voice'], 'the panel and its tabs', r['tabs'])
    ok(r['left'], 'the picture is left of the parameters')
    ok(r['presetRow'], 'the preset row sits at the top of the parameter side')
    ok(r['presets'] >= 17, 'Default + 16 presets', r['presets'])
    ok(r['dbx'] == 'cx,cy,morph|size,rip,cut,gain', 'the dial-box table has a Topograph line', r['dbx'])
    ok(r['lv'][0] == 2 and r['lv'][1] in (0, 1), 'Centre X is a main dial, Tilt is not', r['lv'])
    ok(r['ivt'] and r['moved'][2] > r['moved'][0] and r['moved'][3] > r['moved'][1], 'dragging the centre handle moves Centre X / Y', r.get('moved'))
    ok(r['live'] > 1e-3, 'a held key sounds live', r['live'])
    ok(r['rep'] and r['rep0'] >= 1, 'a held key feeds the picture', [r['rep'], r['rep0']])
    ok(r['paintMs'] < 4, 'a live picture frame paints in under 4 ms (cached landscape)', r['paintMs'])
    print('INFO a picture frame with a new landscape every time (morph moving):', r['paintNewMs'], 'ms')
    if SHOT:
        pg.wait_for_timeout(300); el = pg.query_selector('#fxin .phid')
        if el: el.screenshot(path=SHOT)
        for k in range(1, 5):
            try:
                pg.click('#fxin .phid [data-phtab="%d"]' % k); pg.wait_for_timeout(200)
                if el: el.screenshot(path=SHOT.replace('.png', '-tab%d.png' % k))
            except Exception as e: print('shot', e)
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('taskTPG: %d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
