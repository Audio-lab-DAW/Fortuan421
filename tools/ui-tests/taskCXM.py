"""Task CXM (16 Dec 2026): Cortex's Microphone box (input device, channel, Test level bar + state, Listen puts the track in 421Thalamus's
input monitoring list), the notice that says why there is no sound in the desktop app, and the Updates window of an app shell that cannot
see itself (offers the full app download). Headless Chrome with Chrome's fake microphone (a beep), in the cloud, not on the Mac.
  python3 tools/ui-tests/taskCXM.py [index.html]"""
# for: task CXM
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
      const box=()=>fxin.querySelector('.phid .cxm'),o={};o.box=!!box();o.inTab=!!box()&&box().closest('.phipg').dataset.phpg==='0';
      o.devs=box()?box().querySelectorAll('select[data-cxm=dev] option').length:0;o.state0=box()&&box().querySelector('.cxms').textContent;
      box().querySelector('[data-cxm=test]').click();await w(1000);o.bgs=[];for(let i=0;i<30;i++){await w(50);o.bgs.push(box().querySelector('.cxmm i').style.backgroundPosition)}await w(1000);o.testing=!!CXM_HOOKS.S.test;o.state1=box().querySelector('.cxms').textContent;
      o.labels=(CXM_HOOKS.S.ins||[]).filter(d=>d.label).length;await w(7000);o.stopped=!CXM_HOOKS.S.test&&!CXM_HOOKS.S.raf;o.state2=box().querySelector('.cxms').textContent;
      o.want0=CXM_HOOKS.want(t);UI.crxEng=true;CRX.cap={cortex:true,cortexIn:true};box().querySelector('[data-cxm=listen]').click();await w(300);
      o.src=t.inst.src;o.want1=CXM_HOOKS.want(t);o.mon=nbMonMode(t);o.btn=box().querySelector('[data-cxm=listen]').textContent;
      box().querySelector('[data-cxm=listen]').click();await w(200);o.mon2=nbMonMode(t);UI.crxEng=false;
      const s=box().querySelector('select[data-cxm=ch]');s.value='r';s.dispatchEvent(new Event('change',{bubbles:true}));o.ch=UI.inCh;s.value='st';s.dispatchEvent(new Event('change',{bubbles:true}));
      o.why0=CXM_HOOKS.why();window.audiolabDesktop={isDesktop:true,nativeEngine:{}};NBE.on=true;CRX.caps=false;NBE.info={version:'alengine 1.49'};o.why1=CXM_HOOKS.why();
      NBU.r={nativeTest:false,installed:{shell:'1.518.0',engineVersion:'1.49',page:VERSION}};o.stuck=CXM_HOOKS.stuck();updOpen();await w(300);
      const d=document.getElementById('updDlg');o.upd=d&&d.querySelector('.upds')?d.querySelector('.upds').textContent:'';o.dlBtn=!!(d&&d.querySelector('[data-cxmup]'));
      NBU.r.nativeTest=true;o.stuck2=CXM_HOOKS.stuck();NBE.on=false;CRX.caps=null;delete window.audiolabDesktop;try{updClose()}catch(e){}
      UI.cxmX=true;renderFx();await w(200);o.off=!fxin.querySelector('.phid .cxm');UI.cxmX=false;
      return JSON.stringify(o)})()"""))
    ok(r['box'] and r['inTab'], 'Microphone box on the first tab, Sound (task CXL moved it from Input)')
    ok(r['devs'] >= 1 and 'Test' in (r['state0'] or ''), 'input list and a first state line', [r['devs'], r['state0']])
    ok(r['testing'] and 'Working' in r['state1'], 'Test opens the (fake) microphone and says Working', r['state1'])
    ok(any(x and not x.startswith('100%') for x in r['bgs']), 'the level bar moves (background only)', sorted(set(r['bgs']))[:4])
    ok(r['labels'] >= 1, 'device names appear once the microphone is allowed', r['labels'])
    ok(r['stopped'] and 'Working' in r['state2'], 'the test stops by itself after 8 s and keeps the result', r['state2'])
    ok(r['want0'] is False and r['src'] == 'Audio' and r['want1'] and r['mon'] == 'in' and r['btn'].startswith('Listening'), 'Listen sets Input to Audio and puts the track in the monitoring list (mode in)', [r['src'], r['mon']])
    ok(r['mon2'] == 'off', 'Listen again takes it out')
    ok(r['ch'] == 'r', 'Channel sets the app input channel', r['ch'])
    ok(r['why0'] == '' and 'has no Cortex yet' in r['why1'] and '1.49' in r['why1'], 'notice says the engine is too old in the desktop app', r['why1'])
    ok(r['stuck'] and r['stuck']['shell'] == '1.518' and 'Only the page' in r['upd'] and r['dlBtn'], 'Updates window of a stuck shell offers the full app download', r['upd'][:90])
    ok(r['stuck2'] is None, 'a shell that sees itself is left alone')
    ok(r['off'], 'off switch UI.cxmX removes the box')
    errs = [e for e in errs if 'A.on is not a function' not in e]   # the test's bare window.audiolabDesktop stub, not the page
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('%d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
