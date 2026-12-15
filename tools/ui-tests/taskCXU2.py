"""Task CX-U2 (15 Dec 2026, Ilja): the Cortex display driven by the engine report (Map and Harmonics views, view tabs), v2 models in the lists,
no 'engine not built' texts, absent layers dimmed (engine caps, v1 models). Measured in headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskCXU2.py [index.html]"""
# for: task CX-U2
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
      S.tracks.length=0;S.bpm=120;const t=mkTrack('inst','cortex','Cx');S.tracks.push(t);selT=t.id;t.inst.ma='proxima-beam-v2';changed(true);renderFx();await w(500);
      const ids=CRX_HOOKS.models().map(m=>m.id),d=()=>fxin.querySelector('.dev.idev.phid'),cv=()=>d().querySelector('canvas.phiviz'),sig=()=>cv().toDataURL().length;
      const o={v2:['proxima-beam-v2','psy-bass-v2','base-v2'].every(i=>ids.includes(i)),opts:[...d().querySelectorAll('select[data-phs=ma] option')].map(x=>x.value),rep:PHY.reg.cortex.rep};
      /* a report: bytes packed 3 to a number */
      const rep=(o2)=>{const v=new Array(65).fill(0);/* v[0] = n (new reports), v[1+k] = number k of the layout */v[0]=1;v[1]=1;v[2]=1;v[3]=o2.n;v[4]=o2.f0;v[5]=o2.ld;v[6]=o2.lat;v[7]=0.5;v[8]=o2.harm;
        const pk=(arr,at)=>{for(let i=0;i<arr.length;i++){v[1+at+(i/3|0)]+=arr[i]*Math.pow(256,i%3)}};
        pk(o2.H,8);pk(o2.N,30);pk(o2.A,36);v[1+44]=o2.fl;v[1+45]=-12;v[1+46]=-30;[0.7,0.3,0,0].forEach((x,i)=>{v[1+47+i]=x});return v};
      const H=[...Array(64)].map((_,i)=>Math.round(255*Math.max(0,1-i/40))),Nz=[...Array(16)].map((_,i)=>40+i*8),A=[...Array(24)].map((_,i)=>i*10);
      UI.crxEng=true;renderFx();await w(500);o.idle=sig();
      const send=x=>{nbMIn({di:{[String(t.id)]:rep(x)}})};
      send({n:2,f0:440,ld:-14,lat:0,harm:40,H,N:Nz,A,fl:1|2|4|8});await w(400);o.live=sig();o.seq=PHYI.st.get(String(t.id)).seq;o.D=CRX_HOOKS.report();
      o.dec=o.D?{n:o.D.n,f0:o.D.f0,harm:o.D.harm,h0:o.D.H[0],h39:Math.round(o.D.H[39]*255),n3:Math.round(o.D.N[3]*255),a5:Math.round(o.D.A[5]*255),w:[o.D.W[0],o.D.W[1]],fl:o.D.fl}:null;
      /* idle: nothing new, nothing repainted */
      const s0=PHYI.st.get(String(t.id)).seq;await w(600);o.still=PHYI.st.get(String(t.id)).seq===s0&&sig()===o.live;
      /* view tab: press inside the Harmonics tab */
      const c=cv(),rc=c.getBoundingClientRect(),tb=CRXTAB.r[1];const ev=new PointerEvent('pointerdown',{bubbles:true,cancelable:true,button:0,clientX:rc.left+(tb[0]+tb[2])/2/CRXTAB.w*rc.width,clientY:rc.top+(tb[1]+tb[3])/2/CRXTAB.h*rc.height});c.dispatchEvent(ev);await w(400);
      o.view=t.inst.dview;o.harm=sig();o.differs=o.harm!==o.live;
      /* dimmed layers: v1 model, then an engine without v2 / body */
      t.inst.ma='proxima-beam';renderFx();await w(300);const dim=k=>!!d().querySelector('[data-c="fx:cx:'+k+'"].phoff,[data-bk="'+k+'"].phoff');
      o.v1=[dim('lw'),dim('ls'),dim('room'),dim('body')];
      t.inst.ma='proxima-beam-v2';CRX.cap={cortex:true,cortexIn:true,cortexV2:true,cortexBody:true};renderFx();await w(300);o.v2=[dim('lw'),dim('room'),dim('body')];
      CRX.cap={cortex:true,cortexIn:false,cortexV2:false,cortexBody:false};renderFx();await w(300);o.old=[dim('lw'),dim('room'),dim('body'),dim('gate'),dim('level')];
      o.label=CRXOPT.length;o.names=CRX_HOOKS.models().filter(m=>/v2/.test(m.id)).map(m=>m.name);
      o.desc=FXDESC.cortex;o.hint=PRESETS.cortex&&PRESETS.cortex.desc;
      return JSON.stringify(o)})()"""))
    ok(r['v2'] and all(x in r['opts'] for x in ['proxima-beam-v2', 'psy-bass-v2', 'base-v2']), 'v2 models in the list and the menu', r['opts'])
    ok(r['rep'] == 64, 'the device takes the 64-number report', r['rep'])
    d = r['dec']
    ok(d and d['n'] == 2 and abs(d['f0'] - 440) < 1e-3 and d['harm'] == 40 and d['h0'] == 1 and d['h39'] == r['dec']['h39'] and d['fl'] == 15, 'report decodes (voices, f0, harmonics, flags)', d)
    ok(d and d['w'] == [0.7, 0.30000001192092896] or d and abs(d['w'][0] - .7) < 1e-6, 'map weights from the report', d and d['w'])
    ok(d and d['h39'] == round(255 * (1 - 39 / 40)) or d and abs(d['h39'] - 6) <= 1, 'harmonic bytes unpacked', d and d['h39'])
    ok(d and d['n3'] == 64 and d['a5'] == 50, 'noise bands and units unpacked', [d and d['n3'], d and d['a5']])
    ok(r['live'] != r['idle'], 'the picture changes when a report arrives', [r['idle'], r['live']])
    ok(r['still'], 'nothing is repainted while no new report arrives')
    ok(r['view'] == 'Harmonics' and r['differs'], 'the Harmonics tab switches the view and repaints', r['view'])
    ok(r['v1'] == [True, True, True, False], 'a v1 model dims wavetable, shaper and room (not body)', r['v1'])
    ok(r['v2'] == [False, False, False], 'a v2 model on a full engine dims nothing', r['v2'])
    ok(r['old'] == [True, True, True, True, False], 'an older engine dims what it lacks (v2 layers, body and room, tracking)', r['old'])
    ok('not built yet' not in (r['desc'] or '') and 'not built yet' not in (r['hint'] or ''), 'no engine-not-built text', [r['desc'], r['hint']])
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('taskCXU2: %d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
