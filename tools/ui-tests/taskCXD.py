"""Task CXD (17 Dec 2026): Cortex's Microphone box says why 421Thalamus hears nothing (engine refused the rate, no input open, input
level 0) and, while it works, the input level and the rate conversion. Headless Chrome with a stubbed engine status.
  python3 tools/ui-tests/taskCXD.py [index.html]"""
# for: task CXD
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
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required", "--use-fake-ui-for-media-stream", "--use-fake-device-for-media-stream"], **kw)
    ctx = b.new_context(viewport={"width": 3000, "height": 1000}); ctx.grant_permissions(["microphone"], origin="https://app.test")
    pg = ctx.new_page(); errs = []
    pg.on("pageerror", lambda e: errs.append(str(e)[:300]))
    pg.route("https://app.test/**", lambda r: r.fulfill(body=src, content_type="text/html"))
    pg.goto("https://app.test/"); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000); pg.wait_for_timeout(3000)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    r = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));try{if(play.on)stop()}catch(e){}
      S.tracks.length=0;const t=mkTrack('inst','cortex','Cx');S.tracks.push(t);selT=t.id;changed(true);renderFx();await w(500);
      const id=String(t.id),line=()=>{const s=fxin.querySelector('.phid .cxm .cxms');return s?s.className+'|'+s.textContent:''},o={};
      window.audiolabDesktop={isDesktop:true,nativeEngine:{}};UI.crxEng=true;CRX.cap={cortex:true,cortexIn:true};
      CXM_HOOKS.S.on.add(id);t.inst.src='Audio';
      NBMO.err='the input runs at 48000 Hz and the output at 44100 Hz: set both to the same rate to listen';NBMO.ids=new Set();cxmLine(id);await w(50);o.rate=line();
      NBMO.err='';NBMO.ids=new Set([id]);NBE.st={rate:44100,inputOn:false,inPeak:0,monitor:{live:false}};cxmLine(id);o.noIn=line();
      NBE.st={rate:44100,inputOn:true,inPeak:0,monitor:{live:false}};cxmLine(id);o.notLive=line();
      NBE.st={rate:44100,inputOn:true,inPeak:0,monitor:{live:true,inRate:48000,rs:1000}};CXD_HOOKS.S.z=0;nbVbRefresh();nbVbRefresh();await w(50);o.zero=line();o.z=CXD_HOOKS.S.z;
      NBE.st={rate:44100,inputOn:true,inPeak:0.1,monitor:{live:true,inRate:48000,rs:5000}};nbVbRefresh();await w(50);o.work=line();o.z2=CXD_HOOKS.S.z;
      NBMO.err='x';NBMO.sig='abc';cxmListen(t);o.sigCleared=NBMO.sig===''||NBMO.sig!=='abc';o.errCleared=NBMO.err==='';
      UI.cxdX=true;CXM_HOOKS.S.on.add(id);NBMO.ids=new Set([id]);NBE.st={rate:44100,inputOn:false,inPeak:0,monitor:{}};cxmLine(id);o.off=line();UI.cxdX=false;
      delete window.audiolabDesktop;UI.crxEng=false;NBE.st=null;CXM_HOOKS.S.on.clear();
      return JSON.stringify(o)})()"""))
    ok('bad' in r['rate'] and '48 kHz' in r['rate'] and '44.1 kHz' in r['rate'] and 'update the app' in r['rate'], 'a refused rate says both rates and what to do', r['rate'])
    ok('bad' in r['noIn'] and 'no audio input open' in r['noIn'], 'no input open is said', r['noIn'])
    ok('warn' in r['notLive'] and 'not hearing it yet' in r['notLive'], 'not routed yet is said', r['notLive'])
    ok('bad' in r['zero'] and 'Input level 0' in r['zero'] and r['z'] >= 2, 'two silent status reads say input level 0', r['zero'])
    ok('ok' in r['work'] and '-20 dB' in r['work'] and 'converted 48 kHz → 44.1 kHz' in r['work'] and r['z2'] == 0, 'while working: the level and the conversion', r['work'])
    ok(r['sigCleared'] and r['errCleared'], 'pressing Listen again retries a refused input')
    ok('no audio input open' not in r['off'], 'off switch UI.cxdX', r['off'])
    errs = [e for e in errs if 'A.on is not a function' not in e]
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('%d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
