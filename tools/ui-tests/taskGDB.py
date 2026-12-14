"""Task GDB (14 Dec 2026, Ilja): the Glue Compressor ('glue') and the Drum Bus ('dbus'). Both can be added, show the picture on the left and
the parameters on the right in tabs under the preset row, switch tabs, play through their worklets (reports arrive), change the sound
when on and pass it unchanged when off, render with no NaN, and the Glue's needle reads the reduction.
Measured in headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskGDB.py [index.html]"""
# for: task GDB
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
      S.tracks.length=0;S.bpm=120;const t=mkTrack('inst','kick','K');t.vol=1;t.fx=[mkFx('glue'),mkFx('dbus')];t.fx[0].p.thr=-24;t.clips=[{id:'c1',start:0,len:16,off:0,name:'K',notes:[0,1,2,3,4,5,6,7].map(s=>({p:36,s,l:.25,v:1}))}];S.tracks.push(t);selT=t.id;changed(true);renderFx();ensureCtx();await ctx.resume();syncGraph();await w(500);
      const dv=[...fxin.querySelectorAll('.dev.gdbdev')].map(d=>({tabs:[...d.querySelectorAll('.acxT')].map(b=>b.textContent),kn:d.querySelectorAll('.gdbk .kn').length,pre:!!d.querySelector('.dfs select[data-x=pre]'),cv:!!d.querySelector('.dfv canvas.viz'),side:!!d.querySelector('.dfc>.spside')}));
      const pk=x=>{let m=0;for(let i=0;i<x.length;i++)m=Math.max(m,Math.abs(x[i]));return m};const a=await renderMix(48000,0,2,0,false,null,false);
      t.fx.forEach(f=>f.on=false);changed(true);const b=await renderMix(48000,0,2,0,false,null,false);t.fx.forEach(f=>f.on=true);changed(true);
      let nan=false;for(const v of a.getChannelData(0))if(!isFinite(v)){nan=true;break}
      pos=0;start();await w(1500);const X=[...NODES.get(t.id).fxm.values()].map(x=>Object.assign({},x.m));stop();
      return JSON.stringify({dv,on:pk(a.getChannelData(0)),off:pk(b.getChannelData(0)),nan,X,ids:GDB_HOOKS.types})})()"""))
    ok(len(r['dv']) == 2, 'both devices rendered with tabs', len(r['dv']))
    ok(r['dv'][0]['tabs'] == ['Glue', 'Detector', 'Output'] and r['dv'][1]['tabs'] == ['Drive', 'Transients', 'Boom', 'Output'], 'tab names', [d['tabs'] for d in r['dv']])
    ok(all(d['pre'] and d['cv'] and d['side'] and d['kn'] >= 1 for d in r['dv']), 'picture left, presets and tab controls right', r['dv'])
    ok(not r['nan'] and r['on'] > 0.01, 'renders with sound and no NaN', r['on'])
    ok(abs(r['on'] - r['off']) > 1e-3, 'on changes the sound, off passes it', [r['on'], r['off']])
    ok(r['X'][0].get('gr', 0) < -1 and 'i' in r['X'][1], 'the worklets report while playing (Glue reduction dB, Drum Bus levels)', r['X'])
    ok(r['ids'] == ['glue', 'dbus'], 'type ids', r['ids'])
    R("(()=>{fxin.querySelector('.gdbdev [data-acxt=out]').click();return 1})()"); pg.wait_for_timeout(300)
    t = json.loads(R("JSON.stringify([UI.acxTabs.glue,fxin.querySelector('.gdbdev .acxT.on').textContent,[...fxin.querySelector('.gdbdev').querySelectorAll('.gdbk .kn')].length])"))
    ok(t[0] == 'out' and t[1] == 'Output' and t[2] == 2, 'a tab click shows its controls (Make-up, Mix) and is remembered', t)
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('taskGDB: %d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
