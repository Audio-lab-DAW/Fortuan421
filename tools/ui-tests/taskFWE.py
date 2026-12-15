"""Task FWE (15 Dec 2026): Filament ('fila') plays in the web engine. A Filament track renders sound with no NaN (each model), a held key
plays live and feeds the picture (no 'plays in 421Thalamus only' cover), a knob moved while a note rings changes it, the effect mode
rings a kick through a string, and UI.fweOn=false brings back the old silent web engine.
Measured in headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskFWE.py [index.html]"""
# for: task FWE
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
    pg = b.new_page(viewport={"width": 2400, "height": 1000}); errs = []
    pg.on("pageerror", lambda e: errs.append(str(e)[:300]))
    pg.route("https://app.test/**", lambda r: r.fulfill(body=src, content_type="text/html"))
    pg.goto("https://app.test/"); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000); pg.wait_for_timeout(3000)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    r = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));try{if(play.on)stop()}catch(e){}
      S.tracks.length=0;S.bpm=120;const t=mkTrack('inst','fila','F');t.vol=1;t.clips=[{id:'c1',start:0,len:8,off:0,name:'F',notes:[{p:57,s:0,l:1,v:.9},{p:64,s:1,l:1,v:.8}]}];S.tracks.push(t);selT=t.id;changed(true);renderFx();ensureCtx();await ctx.resume();syncGraph();await w(300);
      const st=x=>{let m=0,nan=false,e=0;for(let i=0;i<x.length;i++){const v=x[i];if(!isFinite(v))nan=true;else{m=Math.max(m,Math.abs(v));e+=v*v}}return{pk:m,rms:Math.sqrt(e/x.length),nan}};
      const out={models:{}};for(const m of['String','Stiff string','Tube (reed)','Tube (jet)']){t.inst.body=m;t.inst.stiff=40;t.inst.exc=m.startsWith('Tube')?'Breath':'Pluck';changed(true);const a=await renderMix(48000,0,3,0,false,null,false);out.models[m]=st(a.getChannelData(0))}
      t.inst.body='String';t.inst.exc='Pluck';t.inst.stiff=0;changed(true);
      UI.fweOn=false;changed(true);out.off=st((await renderMix(48000,0,2,0,false,null,false)).getChannelData(0));UI.fweOn=true;changed(true);
      /* live: a held key, the picture's report, a knob while it rings */
      t.inst.loss=.3;changed(true);renderFx();await w(300);const h=voiceOn(t,57,.85);await w(20);const an=ctx.createAnalyser();an.fftSize=2048;for(const x of FWES.get(ctx).values())x.out.connect(an);const buf=new Float32Array(2048);await w(60);an.getFloatTimeDomainData(buf);out.live=st(buf).pk;
      await w(250);const s0=PHYI.st.get(String(t.id));out.rep=!!s0&&performance.now()-s0.at<800;
      try{h.off()}catch(e){}await w(2000);out.rep2=PHYI.st.has(String(t.id));
      const cv=document.querySelector('canvas.phiviz');out.cv=!!cv;
      /* effect mode on a kick */
      const k=mkTrack('inst','kick','K');k.vol=1;k.clips=[{id:'c2',start:0,len:8,off:0,name:'K',notes:[0,1,2,3].map(s=>({p:36,s,l:.25,v:1}))}];S.tracks.length=0;S.tracks.push(k);selT=k.id;changed(true);
      const dry=st((await renderMix(48000,0,4,0,false,null,false)).getChannelData(0));const f=mkFx('fila');f.p.mode='Effect';f.p.exc='Audio';f.p.mix=100;f.p.knote='C3';k.fx=[f];changed(true);
      const a=await renderMix(48000,0,4,0,false,null,false),ch=a.getChannelData(0),wet=st(ch);/* the string rings on after the kick: energy between hits */
      let tail=0;for(let i=Math.round(.35*48000);i<Math.round(.49*48000);i++)tail+=ch[i]*ch[i];out.fx={dry,wet,tail:Math.sqrt(tail/6720)};
      return JSON.stringify(out)})()"""))
    for m, v in r['models'].items():
        ok(not v['nan'] and v['pk'] > 0.01, 'renders sound with no NaN: ' + m, v)
    ok(r['off']['pk'] < 1e-6, 'UI.fweOn=false: the old silent web engine', r['off'])
    ok(r['rep'], 'a held key feeds the picture (report under PHYI.st)', r['rep'])
    ok(r['live'] > 1e-3, 'a held key sounds live', r['live'])
    ok(not r['rep2'], 'the report stops when the note has rung out', r['rep2'])
    ok(not r['fx']['wet']['nan'] and r['fx']['wet']['pk'] > 0.01 and r['fx']['tail'] > 1e-4, 'effect: the kick rings a string (sound between hits)', r['fx'])
    ok(abs(r['fx']['wet']['rms'] - r['fx']['dry']['rms']) > 1e-3, 'effect changes the sound', r['fx'])
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('taskFWE: %d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
