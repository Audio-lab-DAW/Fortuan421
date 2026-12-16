"""Task CX-U3 (16 Dec 2026): the Cortex Train page with a fake Train helper (window.CXT_FAKE): first Train downloads the helper, progress
paints in place, Play pauses and Stop resumes, Listen now plays the snapshot, the finished model is under Mine and inside the project,
a project's model goes to the shell once. Headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskCXU3.py [index.html]"""
# for: task CX-U3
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
FAKE = """window.CXT_FAKE=(()=>{const L=[],F={calls:[],have:false,cbs:[],
  status:()=>Promise.resolve({ok:true,have:F.have,running:null}),
  download:()=>{F.calls.push('download');F.cbs.forEach(c=>c({t:'download',got:5,total:10}));F.have=true;F.cbs.forEach(c=>c({t:'download',got:10,total:10,done:true}));return Promise.resolve({ok:true})},
  start:m=>{F.calls.push('start');F.m=m;return Promise.resolve({ok:true,id:'jabc123'})},
  pause:()=>{F.calls.push('pause');return Promise.resolve(true)},resume:()=>{F.calls.push('resume');return Promise.resolve(true)},stop:()=>{F.calls.push('stop');return Promise.resolve(true)},
  keep:(j,w,id)=>{F.calls.push('keep:'+w+':'+id);return Promise.resolve({ok:true})},
  read:(j,w)=>Promise.resolve(new Uint8Array(w==='model'?[1,2,3,4]:[9,9])),
  put:(id,a)=>{F.calls.push('put:'+id+':'+a.length);return Promise.resolve({ok:true})},
  onProgress:cb=>{F.cbs.push(cb);return()=>{}},emit:d=>F.cbs.forEach(c=>c(Object.assign({job:'jabc123'},d)))};return F})();"""
with sync_playwright() as p:
    kw = {"executable_path": "/usr/bin/google-chrome"} if os.path.exists("/usr/bin/google-chrome") and not os.environ.get("CI") else {}
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"], **kw)
    pg = b.new_page(viewport={"width": 3000, "height": 1000}); errs = []
    pg.on("pageerror", lambda e: errs.append(str(e)[:300]))
    pg.add_init_script(FAKE)
    pg.route("https://app.test/**", lambda r: r.fulfill(body=src, content_type="text/html"))
    pg.goto("https://app.test/"); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000); pg.wait_for_timeout(3000)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    r = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));const F=window.CXT_FAKE;try{if(play.on)stop()}catch(e){}
      S.tracks.length=0;const t=mkTrack('inst','cortex','Cx');S.tracks.push(t);selT=t.id;changed(true);renderFx();await w(400);
      const pgT=()=>fxin.querySelector('.phid .crxtr'),o={};o.page=!!pgT();o.train=!!pgT()&&!!pgT().querySelector('[data-cxt="train"]');o.listen0=pgT()&&pgT().querySelector('[data-cxt="listen"]').disabled;
      pgT().querySelector('[data-cxt="train"]').click();await w(100);o.noFiles=CRX_HOOKS.train.err;
      cxtAdd([{name:'cello take.wav',cxtPath:'/x/cello take.wav'},{name:'notes.txt',cxtPath:'/x/notes.txt'}]);await w(200);o.files=CRX_HOOKS.train.files.length;o.name=CRX_HOOKS.train.name;
      pgT().querySelector('[data-cxt="train"]').click();await w(400);o.calls1=F.calls.slice();o.m=F.m;o.id=CRX_HOOKS.train.id;o.stopBtn=!!pgT().querySelector('[data-cxt="stop"]');
      const el=pgT();F.emit({t:'progress',step:20,sec_per_step:1.05,eta_s:300,loss:3});await w(100);o.same=el===pgT();o.line=pgT().querySelector('[data-cxt="line"]').textContent;o.bar=pgT().querySelector('.crxpb>i').style.width;
      sclk('go');await w(50);sclk('stop');await w(50);o.calls2=F.calls.slice(o.calls1.length);
      F.emit({t:'snapshot',path:'/s',step:60});await w(100);o.listen1=pgT().querySelector('[data-cxt="listen"]').disabled;pgT().querySelector('[data-cxt="listen"]').click();await w(300);o.ma1=t.inst.ma;
      F.emit({t:'done',path:'/m',performer:'/p',steps:600});F.emit({t:'exit',code:0});await w(400);
      o.ma2=t.inst.ma;const M=S.crxModels[o.id];o.saved=M&&{g:M.g,b64:M.b64,p64:M.p64,name:M.name};o.menu=[...fxin.querySelectorAll('.phid select[data-phs=ma] optgroup')].map(g=>g.label);o.trainBack=!!pgT().querySelector('[data-cxt="train"]');
      CRX_HOOKS.train.put.clear();F.calls.length=0;cxtPutAll();await w(100);o.put=F.calls.slice();cxtPutAll();await w(50);o.put2=F.calls.length;
      return JSON.stringify(o)})()"""))
    ok(r['page'] and r['train'] and r['listen0'], 'Train page is live: Train button, Listen now disabled at first')
    ok('wav' in (r['noFiles'] or ''), 'Train without recordings says so', r['noFiles'])
    ok(r['files'] == 1 and r['name'] == 'cello take', 'only .wav recordings are taken; the name comes from the first', [r['files'], r['name']])
    ok(r['calls1'][:2] == ['download', 'start'] and r['m']['files'] == ['/x/cello take.wav'] and r['m']['like'] == 'talk' and r['m']['minutes'] == 10, 'first Train downloads the helper, then starts the job', [r['calls1'], r['m']])
    ok(r['id'].startswith('mine-cello-take-') and r['stopBtn'], 'job running: model id and Stop button', r['id'])
    ok(r['same'] and 'step 20' in r['line'] and r['bar'] not in ('', '0%'), 'progress paints the line and bar in place (no re-render)', [r['line'], r['bar']])
    ok(r['calls2'] == ['pause', 'resume'], 'Play pauses the training, Stop resumes it', r['calls2'])
    ok(r['listen1'] is False and r['ma1'] == r['id'], 'Listen now plays the snapshot on this device', r['ma1'])
    ok(r['saved'] and r['saved']['g'] == 'Mine' and r['saved']['b64'] == 'AQIDBA==' and r['saved']['p64'] == 'CQk=', 'finished model saved inside the project under Mine', r['saved'])
    ok(r['ma2'] == r['id'] and 'Mine' in r['menu'] and r['trainBack'], 'model menu has Mine, page ready to train again', r['menu'])
    ok(r['put'] == ['put:' + r['id'] + ':4'] and r['put2'] == 1, 'a project model goes to the shell once per session', r['put'])
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('%d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
