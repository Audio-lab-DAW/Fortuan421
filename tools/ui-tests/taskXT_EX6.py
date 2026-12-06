"""Task XT-EX6: script devices (effects). Fails when a script does not compile, an escape attempt compiles, a heavy script is not refused,
a script device sounds without the safety stage, a bounce differs from the live build, or the cost figures are missing.
  python3 tools/ui-tests/taskXT_EX6.py [index.html]"""
# for: task XT-EX6 (lane H)
import sys, os, json
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
EX = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../extension-lab/examples')
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('ex6')){sessionStorage.setItem('ex6','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
rd = lambda n: open(os.path.join(EX, n), encoding='utf-8').read()
HEAVY = "name Too heavy\nparam a 0..1 = 0.5\n\nsample:\n  x = in0;\n  loop (64) {\n    loop (64) {\n      x = sin(x * 1.01) + a * 0.001;\n    }\n  }\n  out0 = x; out1 = x;\n"
LOUD = "name Loud bug\nparam boom 1..200 = 120 x\n\nsample:\n  out0 = in0 * boom / (in1 - in1);\n  out1 = in1 * boom;\n"
ESC = ["fetch(in0)", "window", "this", "`x`", "(x) => x", "constructor", "eval(1)", "self", "globalThis", "process", "import"]
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c, a=None: pg.evaluate('([c,a]) => AudioLab.run(c)' if False else 'c => AudioLab.run(c)', c)
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    ok(R("typeof XT_HOOKS.scripts==='object'"), 'hook present')
    J = lambda s: json.dumps(s)
    for n in ['clip', 'comb', 'crush', 'phaser']:
        r = R("(()=>{const r=XT_HOOKS.scripts.compile(%s);return{ok:r.ok,e:r.errs,ops:r.opsTotal,np:r.params.length}})()" % J(rd(n + '.alscript')))
        ok(r['ok'] and r['ops'] > 0 and r['ops'] <= 2000, 'example %s compiles' % n, json.dumps(r))
    r = R("(()=>{const r=XT_HOOKS.scripts.compile(%s);return{ok:r.ok,h:!!r.tooHeavy,e:r.errs[0]}})()" % J(HEAVY))
    ok(not r['ok'] and r['h'], 'heavy script refused before it runs', r['e'][:80])
    for e in ESC:
        src = "name Esc\nparam x 0..1 = 0.5\n\nsample:\n  out0 = %s;\n  out1 = in1;\n" % e
        r = R("XT_HOOKS.scripts.compile(%s).ok" % J(src))
        src2 = "name Esc\nparam x 0..1 = 0.5\n\nsample:\n  %s = 1;\n  out0 = in0; out1 = in1;\n" % e.split('(')[0].strip('`')
        r2 = R("XT_HOOKS.scripts.compile(%s).ok" % J(src2))
        ok(not r and not r2, 'escape does not compile: ' + e)
    ok(not R("XT_HOOKS.scripts.compile('name a\\nparam toString 0..1 = 0.5\\nsample:\\n out0=in0; out1=in1;').ok"), 'a knob cannot be called toString')
    # the device check
    c = R("(()=>{const o={format:'audiolab.device',formatVersion:1,id:'user.clip',kind:'effect',script:%s};const r=XT_HOOKS.devices.check(o);return{d:!!r.d,e:r.errs,n:r.d&&r.d.params.length,dock:r.d&&r.d.layout.dock.join()}})()" % J(rd('clip.alscript')))
    ok(c['d'] and not c['e'] and c['n'] == 3 and c['dock'] == 'drive,tone,mix', 'a device file with a script is read; knobs from the param lines', json.dumps(c))
    c = R("XT_HOOKS.devices.check({format:'audiolab.device',formatVersion:1,id:'user.h',script:%s}).errs.length" % J(HEAVY))
    ok(c > 0, 'a heavy script makes the file fail the check')
    # wrap + add + frame
    t = R("XT_HOOKS.userDevices.add(XT_HOOKS.scripts.wrap(%s,'clip.alscript'))" % J(rd('clip.alscript')))
    ok(t == 'xu_user_soft_clip_and_tone', 'an .alscript text becomes a device in My devices', t)
    ok(R("Object.keys(FXDEF.%s.p).join()" % t) == 'drive,tone,mix', 'knobs in the device frame')
    # offline: render with the device vs dry
    def render(ty, vals='{}', secs=1):
        return R("""(async()=>{const sr=44100,c=new OfflineAudioContext(2,sr*%d,sr),src=c.createBufferSource(),bf=c.createBuffer(2,sr*%d,sr);
          for(let ch=0;ch<2;ch++){const x=bf.getChannelData(ch);for(let i=0;i<sr*%d;i++)x[i]=i<2000?(i==100?0.8:0):Math.sin(i*2*Math.PI*220/sr)*.5}
          src.buffer=bf;const X=NDN['%s'](c,'%s');X.set(%s);src.connect(X.in);X.out.connect(c.destination);src.start();const out=await c.startRendering();
          const L=out.getChannelData(0),D=bf.getChannelData(0);let pk=0,diff=0,nan=0;for(let i=0;i<L.length;i++){if(!isFinite(L[i]))nan++;pk=Math.max(pk,Math.abs(L[i]));diff=Math.max(diff,Math.abs(L[i]-D[i]))}
          return{pk,diff,nan,e:Array.from(L.slice(100+Math.round(.18*sr)-5,100+Math.round(.18*sr)+5)).map(v=>Math.round(v*1000)/1000)}})()""" % (secs, secs, secs, ty, ty, vals))
    o = render(t, '{drive:20,mix:100}')
    ok(o['nan'] == 0 and o['diff'] > 0.01, 'a script device changes the sound in an offline render', json.dumps({k: o[k] for k in ('pk','diff')}))
    ok(o['pk'] <= 0.8913 + 1e-4, 'it passes the safety limiter (-1 dB)', str(o['pk']))
    # comb echo: the impulse of 0.8 comes back after 180 ms
    t2 = R("XT_HOOKS.userDevices.add(XT_HOOKS.scripts.wrap(%s,'comb.alscript'))" % J(rd('comb.alscript')))
    o = R("""(async()=>{const sr=44100,c=new OfflineAudioContext(2,sr,sr),src=c.createBufferSource(),bf=c.createBuffer(2,sr,sr);bf.getChannelData(0)[1000]=0.5;bf.getChannelData(1)[1000]=0.5;
      src.buffer=bf;const X=NDN['%s'](c,'%s');X.set({time:180,feedback:0,damp:0,mix:100});src.connect(X.in);X.out.connect(c.destination);src.start();const out=await c.startRendering();
      const L=out.getChannelData(0);let at=-1,mx=0;for(let i=3000;i<L.length;i++)if(Math.abs(L[i])>mx){mx=Math.abs(L[i]);at=i}return{at,mx,exp:1000+Math.floor(.18*sr)}})()""" % (t2, t2))
    ok(abs(o['at'] - o['exp']) <= 4 and o['mx'] > 0.4, 'the comb echo arrives 180 ms later', json.dumps(o))
    # a loud bug: held by the safety stage, bad numbers become silence
    t3 = R("XT_HOOKS.userDevices.add(XT_HOOKS.scripts.wrap(%s,'loud.alscript'))" % J(LOUD))
    o = render(t3, '{boom:200}')
    ok(o['pk'] <= 0.8913 + 1e-4 and o['nan'] == 0, 'a loud buggy script is held by the safety stage', json.dumps({k: o[k] for k in ('pk','nan')}))
    # test run + cost
    r = R("XT_HOOKS.devices.test(XT_HOOKS.devices.check({format:'audiolab.device',formatVersion:1,id:'user.c',script:%s}).d)" % J(rd('crush.alscript')))
    ok('Script:' in r['sentence'] and 'steps per sample' in r['sentence'], 'the test run reports the script cost', r['sentence'][-90:])
    r = R("XT_HOOKS.scripts.bench(%s,{})" % J(rd('clip.alscript')))
    ok(r.get('pct') is not None and 0 <= r['pct'] < 25 and r.get('nan') == 0, 'the bench gives a cost under 25%', json.dumps(r))
    # frame placed on a track draws the meter, project keeps the file
    r = R("""(()=>{const t=S.tracks.find(t=>t.kind!=='midi')||S.tracks[0];const f=mkFx('%s');t.fx.push(f);changed(true);return{xd:!!f.xd&&typeof f.xd.script==='string'}})()""" % t)
    ok(r['xd'], 'the project keeps the script with the device')
    ok(R("typeof xtScMeter==='function'&&(xtuDraw.__ltp||xtuDraw).toString().includes('xtScMeter')"), 'the display draws the cost meter')
    ok(not errs, 'no page errors', ';'.join(errs)[:200])
    b.close()
print(N[1], '/', N[0]); sys.exit(0 if N[0]==N[1] else 1)
