"""Task CXS (15 Dec 2026): Cortex's model download store, page side, with a fake shell bridge (window.CXS_FAKE). The store models are in the
model menus (Real instruments, "download" until here), the Instruments box sits under Model, picking a model that is not here starts its
download once, progress moves only its bar, a finished download resends the song, offline says so, the web build says desktop app.
Measured in headless Chromium in the cloud.   python3 tools/ui-tests/taskCXS.py [index.html]"""
# for: task CXS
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
    web = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));try{if(play.on)stop()}catch(e){}
      S.tracks.length=0;const t=mkTrack('inst','cortex','Cx');S.tracks.push(t);selT=t.id;changed(true);renderFx();await w(500);
      const d=fxin.querySelector('.dev.idev.phid');return JSON.stringify({box:!!(d&&d.querySelector('.cxs')),foot:d&&d.querySelector('.cxs .cxsf')?d.querySelector('.cxs .cxsf').textContent:'',
        groups:d?[...d.querySelectorAll('select[data-phs=ma] optgroup')].map(x=>x.label):[],opts:d?[...d.querySelectorAll('select[data-phs=ma] option')].map(x=>x.textContent):[]})})()"""))
    ok(web['box'] and 'desktop app' in web['foot'], 'web build: the box says the models download in the desktop app', web['foot'])
    ok('Real instruments' in web['groups'] and any(o.startswith('Strings') for o in web['opts']), 'store models are in the model menus', web['groups'])
    r = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));
      const L=[['strings','Strings'],['brass','Brass'],['flute','Flute'],['reed','Reed'],['voice','Voice']].map(([id,name])=>({id,name,g:'Real instruments',size:520000,have:id==='brass'}));
      const F={calls:[],cb:null,online:true,hold:null,
        status:async()=>({ok:true,online:F.online,list:L.map(x=>Object.assign({},x))}),
        get:id=>{F.calls.push(id);return new Promise(res=>{F.hold=()=>{L.find(x=>x.id===id).have=true;res({ok:true,id})}})},
        remove:async id=>{L.find(x=>x.id===id).have=false;return{ok:true}},onProgress:cb=>{F.cb=cb;return()=>{}}};
      window.CXS_FAKE=F;UI.crxEng=true;CXS.st=null;CXS.off=null;let sent=0;NBE.on=true;NBE.ready=true;const _a=window.audiolabDesktop;
      renderFx();await w(400);const d=()=>fxin.querySelector('.dev.idev.phid');
      const rows=[...d().querySelectorAll('.cxs .cxsr')].map(x=>x.textContent);const ok1=!!d().querySelector('.cxs .cxsok');
      const optS=[...d().querySelectorAll('select[data-phs=ma] option')].find(o=>o.value==='strings'),optB=[...d().querySelectorAll('select[data-phs=ma] option')].find(o=>o.value==='brass');
      const s=d().querySelector('select[data-phs=ma]');s.value='strings';s.dispatchEvent(new Event('change',{bubbles:true}));await w(300);
      const t=S.tracks[0];const calls1=F.calls.slice();
      F.cb({id:'strings',got:260000,total:520000});await w(50);const bar=d().querySelector('.cxs [data-cxsp=strings]');const pc=bar?bar.querySelector('b').textContent:'';
      cxsNeed();await w(50);const calls2=F.calls.length;
      F.hold();await w(400);
      const have=cxsOf('strings').have,ok2=d().querySelectorAll('.cxs .cxsok').length;
      F.online=false;CXS.st=null;await cxsStatus(true);renderFx();await w(200);const foot=d().querySelector('.cxs .cxsf').textContent;
      const optS2=[...d().querySelectorAll('select[data-phs=ma] option')].find(o=>o.value==='strings');
      return JSON.stringify({rows,ok1,optS:optS&&optS.textContent,optB:optB&&optB.textContent,ma:t.inst.ma,calls1,pc,calls2,have,ok2,foot,optS2:optS2&&optS2.textContent,saved:JSON.parse(JSON.stringify(S)).tracks[0].inst.ma})})()"""))
    ok(len(r['rows']) == 5 and r['ok1'], 'Instruments box lists the five models, Brass marked downloaded', r['rows'])
    ok('download' in (r['optS'] or '') and r['optB'] == 'Brass', 'menu says "download" only for models that are not here', [r['optS'], r['optB']])
    ok(r['ma'] == 'strings' and r['calls1'] == ['strings'], 'picking Strings starts its download once', r['calls1'])
    ok(r['pc'] == '50 %', 'progress moves its bar', r['pc'])
    ok(r['calls2'] == 1, 'no second download while one runs', r['calls2'])
    ok(r['have'] and r['ok2'] == 2 and r['optS2'] == 'Strings', 'when done: marked here, menu plain', [r['have'], r['ok2'], r['optS2']])
    ok('Offline' in r['foot'], 'offline says downloads wait for the network', r['foot'])
    ok(r['saved'] == 'strings', 'the choice saves with the project', r['saved'])
    g = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));UI.crxEng=false;NBE.on=false;const F=window.CXS_FAKE;F.calls.length=0;
      CXS.tried.clear();await cxsRemove('voice');await w(100);const t=S.tracks[0];t.inst.mb='voice';cxsNeed();await w(200);renderFx();await w(200);
      const foot=fxin.querySelector('.cxs .cxsf').textContent;return JSON.stringify({calls:F.calls.slice(),foot})})()"""))
    ok(g['calls'] == [] and '1.52' in g['foot'], 'engine without cortexV2: no download by itself, box says from 1.52', g)
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('%d/%d' % (N[1], N[0]))
sys.exit(1 if FAIL else 0)
