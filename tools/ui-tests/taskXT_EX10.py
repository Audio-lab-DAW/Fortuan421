"""Task XT-EX10: script instruments. Fails when an instrument script does not compile, an escape compiles, a heavy one is not refused, a note does not
sound at its pitch, the safety stage is missing, a project does not keep the script, or the effect scripts changed.
  python3 tools/ui-tests/taskXT_EX10.py [index.html]"""
# for: task XT-EX10 (lane H)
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
INIT = "if(!sessionStorage.getItem('ex10')){sessionStorage.setItem('ex10','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,xtWsSeen:1,wsShow:false}))}"
rd = lambda n: open(os.path.join(EX, n), encoding='utf-8').read()
J = json.dumps
HEAVY = "name Too heavy\nkind instrument\nparam a 0..1 = 0.5\n\nsample:\n  x = freq;\n  loop (64) {\n    loop (64) {\n      x = sin(x * 1.01) + a * 0.001;\n    }\n  }\n  out0 = x;\n"
LOUD = "name Loud bug\nkind instrument\nvoices 4\nparam boom 1..200 = 150 x\n\nsample:\n  out0 = boom * 5;\n"
NAN = "name Nan bug\nkind instrument\nparam a 0..1 = 0.5\n\nsample:\n  out0 = a / (age - age);\n"
SINE = "name Sine\nkind instrument\nvoices 2\ntail 0.1\nparam lv 0..1 = 0.5\n\nnote:\n  ph = 0;\n\nsample:\n  ph = ph + freq / sr; ph = ph - floor(ph);\n  out0 = sin(2 * pi * ph) * vel * lv * (1 - clamp(rel / 0.1, 0, 1));\n"
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []; pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.split('?')[0].endswith('/') else r.fulfill(status=404, body='')))
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c)
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=90000); pg.wait_for_timeout(2500)
    ok(R("typeof XT_HOOKS.scripts.instrument==='object'"), 'instrument hook present')
    for n in ['bell', 'pluck']:
        r = R("(()=>{const r=XT_HOOKS.scripts.compile(%s);return{ok:r.ok,e:r.errs,ops:r.opsTotal,inst:!!r.inst,v:r.voices,np:r.params.length}})()" % J(rd(n + '.alscript')))
        ok(r['ok'] and r['inst'] and 0 < r['ops'] <= 2000, 'example %s compiles as an instrument' % n, J(r))
    r = R("(()=>{const r=XT_HOOKS.scripts.compile(%s);return{ok:r.ok,h:!!r.tooHeavy}})()" % J(HEAVY))
    ok(not r['ok'] and r['h'], 'a heavy instrument is refused before it runs')
    for e in ["fetch(freq)", "window", "this", "`x`", "(x) => x", "constructor", "eval(1)", "self", "globalThis", "process", "import", "in0", "in1"]:
        src = "name Esc\nkind instrument\nparam x 0..1 = 0.5\n\nsample:\n  out0 = %s;\n" % e
        src2 = "name Esc\nkind instrument\nparam x 0..1 = 0.5\n\nsample:\n  %s = 1;\n  out0 = 0;\n" % e.split('(')[0].strip('`')
        ok(not R("XT_HOOKS.scripts.compile(%s).ok" % J(src)) and not R("XT_HOOKS.scripts.compile(%s).ok" % J(src2)), 'escape does not compile: ' + e)
    for e in ['freq', 'pitch', 'vel', 'gate', 'age', 'rel']:
        ok(not R("XT_HOOKS.scripts.compile(%s).ok" % J("name a\nkind instrument\n\nsample:\n  %s = 1;\n  out0 = 0;\n" % e)), 'the given value %s cannot be set by the script' % e)
    ok(not R("XT_HOOKS.scripts.compile(%s).ok" % J("name a\nkind instrument\n\nnote:\n  x = gate;\nsample:\n  out0 = 0;\n")), 'gate is not known in note:')
    ok(not R("XT_HOOKS.scripts.compile(%s).ok" % J("name a\nkind instrument\nvoices 40\n\nsample:\n  out0 = 0;\n")), 'voices above 16 are refused')
    ok(not R("XT_HOOKS.scripts.compile(%s).ok" % J("name a\nvoices 4\n\nsample:\n  out0 = in0;\n")), 'voices is only for instruments')
    ok(not R("XT_HOOKS.scripts.compile(%s).ok" % J("name a\nkind instrument\n\ninit:\n  x = 1;\nsample:\n  out0 = 0;\n")), 'init: is refused in an instrument')
    ok(not R("XT_HOOKS.scripts.compile(%s).ok" % J("name a\n\nnote:\n  x = 1;\nsample:\n  out0 = in0;\n")), 'note: is refused in an effect')
    ok(R("XT_HOOKS.scripts.compile(%s).ok" % J(rd('clip.alscript'))) and R("XT_HOOKS.scripts.compile(%s).kernel.includes('MEM')" % J(rd('clip.alscript'))) is False, 'effect scripts still compile the same')
    ok(R("XT_HOOKS.scripts.compile(%s).ok" % J("name e\nparam freq 0..1 = 0.5\n\nsample:\n  gate = freq; age = gate;\n  out0 = in0 * age; out1 = in1;\n")), 'in an effect freq, gate and age are ordinary names')
    # file check
    c = R("(()=>{const o={format:'audiolab.device',formatVersion:1,id:'user.bell',kind:'instrument',script:%s};const r=XT_HOOKS.devices.check(o);return{d:!!r.d,e:r.errs,k:r.d&&r.d.kind,w:r.warns}})()" % J(rd('bell.alscript')))
    ok(c['d'] and not c['e'] and c['k'] == 'instrument' and not any('Only' in w for w in c['w']), 'a device file with an instrument script is read', J(c))
    c = R("XT_HOOKS.devices.check({format:'audiolab.device',formatVersion:1,id:'user.x',kind:'effect',script:%s}).errs.length" % J(rd('bell.alscript')))
    ok(c > 0, 'a file that says effect with an instrument script fails')
    c = R("XT_HOOKS.devices.check({format:'audiolab.device',formatVersion:1,id:'user.x',kind:'instrument',script:%s}).errs.length" % J(rd('clip.alscript')))
    ok(c > 0, 'a file that says instrument with an effect script fails')
    # added: instrument browser
    key = R("XT_HOOKS.userDevices.add(XT_HOOKS.scripts.wrap(%s,'bell.alscript'))" % J(rd('bell.alscript')))
    ok(key == 'xi_user_soft_bell', 'an instrument script becomes an instrument', key)
    ok(R("!!PRESETS['xi_user_soft_bell']&&IBG.some(g=>g[2].includes('xi_user_soft_bell'))&&typeof PZDEV['xi_user_soft_bell']==='function'"), 'it is in the browser and has a device frame')
    ok(not R("!!FXDEF['xu_user_soft_bell']"), 'it is not an effect')
    # sound: a sine instrument at pitch 57 (220 Hz): period by zero crossings; velocity scales
    sine_key = R("XT_HOOKS.userDevices.add(XT_HOOKS.scripts.wrap(%s,'sine.alscript'))" % J(SINE))
    o = R("""(async()=>{const key='%s',I={...PRESETS[key],preset:key},sr=44100,c=new OfflineAudioContext(2,sr,sr),ch={triv:false,dest:c.destination,in:c.destination,end:9};
      XT_HOOKS.scripts.instrument.play(c,I,ch,57,.1,.5,1,0);const out=await c.startRendering();const L=out.getChannelData(0);let zc=[],pk=0,first=-1;
      for(let i=1;i<L.length;i++){if(L[i]!==0&&first<0)first=i;pk=Math.max(pk,Math.abs(L[i]));if(L[i-1]<=0&&L[i]>0&&i>first+50)zc.push(i)}
      const per=(zc[zc.length-1]-zc[0])/(zc.length-1);return{first,hz:sr/per,pk,n:zc.length,end:Math.abs(L[Math.round(.8*sr)])}})()""" % sine_key)
    ok(abs(o['hz'] - 220) < 1.5, 'a note sounds at its pitch (220 Hz)', J(o))
    ok(abs(o['first'] - 4410) <= 2, 'it starts on the sample it was scheduled for', str(o['first']))
    ok(0.2 < o['pk'] <= 0.5001, 'velocity and the knob scale the level (0.5 x 1.0)', str(o['pk']))
    ok(o['end'] < 1e-4, 'the voice is silent after note end plus tail')
    # polyphony and stealing: 3 notes on voices 2
    o = R("""(async()=>{const key='%s',I={...PRESETS[key],preset:key},sr=44100,c=new OfflineAudioContext(2,sr,sr),ch={triv:false,dest:c.destination,in:c.destination,end:9};
      for(const [w,p] of [[.1,57],[.1,64],[.2,69]])XT_HOOKS.scripts.instrument.play(c,I,ch,p,w,.5,1,0);const out=await c.startRendering();const L=out.getChannelData(0);
      let nan=0,pk=0,jump=0;for(let i=1;i<L.length;i++){if(!isFinite(L[i]))nan++;pk=Math.max(pk,Math.abs(L[i]));jump=Math.max(jump,Math.abs(L[i]-L[i-1]))}return{nan,pk,jump}})()""" % sine_key)
    ok(o['nan'] == 0 and o['pk'] <= 0.8913 + 1e-4, 'three notes on two voices: no bad numbers, under the safety ceiling', J(o))
    ok(o['jump'] < 0.2, 'the stolen voice fades without a click', str(o['jump']))
    # safety stage: loud and nan bugs
    for nm, src in [('loud', LOUD), ('nan', NAN)]:
        k = R("XT_HOOKS.userDevices.add(XT_HOOKS.scripts.wrap(%s,'%s.alscript'))" % (J(src), nm))
        o = R("""(async()=>{const key='%s',I={...PRESETS[key],preset:key},sr=44100,c=new OfflineAudioContext(2,sr,sr),ch={triv:false,dest:c.destination,in:c.destination,end:9};
          XT_HOOKS.scripts.instrument.play(c,I,ch,57,.05,.8,1,0);const out=await c.startRendering();const L=out.getChannelData(0);let nan=0,pk=0;for(let i=0;i<L.length;i++){if(!isFinite(L[i]))nan++;pk=Math.max(pk,Math.abs(L[i]))}return{nan,pk}})()""" % k)
        ok(o['nan'] == 0 and o['pk'] <= 0.8913 + 1e-4, 'a buggy %s instrument is held by the safety stage' % nm, J(o))
    # the test run in words
    r = R("XT_HOOKS.scripts.instrument.test(%s,null)" % J(rd('pluck.alscript')))
    ok(r['ok'] and 'steps per sample' in r['sentence'] and 'voices' in r['sentence'], 'the test run reports the cost', r['sentence'][-110:])
    r = R("XT_HOOKS.scripts.bench(%s,{})" % J(rd('bell.alscript')))
    ok(r.get('pct') is not None and 0 <= r['pct'] < 25 and r.get('nan') == 0, 'the bench plays all voices under 25%', J(r))
    # live: the page plays it on a track, the project keeps the script and heals a missing instrument
    r = R("""(()=>{const t=mkTrack('inst','xi_user_soft_bell','Bell');S.tracks.push(t);changed(true);return{x:t.inst.xs===PRESETS['xi_user_soft_bell'].xs,p:t.inst.preset,ok:xsiOK(t.inst),pa:pvAny(t.inst)}})()""")
    ok(r['x'] and r['ok'] and r['pa'], 'a track made from it holds the script', J(r))
    o = R("""(async()=>{const t=S.tracks[S.tracks.length-1];ensureCtx();await ctx.resume();syncGraph();const h=voiceOn(t,60,.8);await new Promise(r=>setTimeout(r,900));const N=NODES.get(t.id),st=XSIM.get(ctx)&&XSIM.get(ctx).get(N.in);
      const out={st:!!st,node:!!(st&&st.node),fail:st&&st.fail,v:st&&st.cost.voices};if(h)h.off(false);return out})()""")
    ok(o['st'] and o['node'] and not o.get('fail'), 'a played key builds the engine on the live context', J(o))
    h = R("""(()=>{const s=JSON.stringify(S),k='xi_user_soft_bell';delete PRESETS[k];delete IPRE[k];delete PZDEV[k];const S2=JSON.parse(s);const n=XT_HOOKS.scripts.instrument.heal(S2);return{n,def:!!PRESETS[k],pz:typeof PZDEV[k]}})()""")
    ok(h['n'] == 1 and h['def'] and h['pz'] == 'function', 'a project heals an instrument missing from this browser', J(h))
    h = R("""(()=>{const t=S.tracks[S.tracks.length-1];const el=document.createElement('div');el.innerHTML=PZDEV[t.inst.preset](t,t.inst,(id,l,sp,g,s)=>'<i data-kn="'+id+'">'+l+'</i>');return{h:el.innerHTML.length,kn:el.querySelectorAll('[data-kn]').length}})()""")
    ok(h['kn'] == 3 and h['h'] > 200, 'the device frame shows the knobs from the script', J(h))
    ok(R("typeof xtScMeter==='function'&&(xsiDraw.__ltp||xsiDraw).toString().includes('xtScMeter')"), 'the display draws the cost meter')
    ok(R("SCM.has('device.newInstrument')"), 'command device.newInstrument exists')
    ok(not errs, 'no page errors', ';'.join(errs)[:300])
    b.close()
print(N[1], '/', N[0]); sys.exit(0 if N[0] == N[1] else 1)
