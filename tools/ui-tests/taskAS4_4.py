#!/usr/bin/env python3
# for: task AS4
# API 7 Dec: the stand-in bounce is set before nbApi's cached copy (NBEP) is made again
"""Task AS4 C4: Proxima Centauri's presets (lane AS1's docs/alpha-centauri-presets.json): the menu in AS1's groups with plain tooltips,
   every preset applies every value of the json and reaches the engine message; Core, Hollow, Prime, Shard come first and Core is the
   default; the Wave note pickers; a sample dropped on the plain panel becomes the isotope and comes back with the saved song; the
   Preview key holds a note in 421Thalamus (a stand-in engine) and lets go; Render puts the stand-in render on a new audio track;
   screenshots at 2194x1139 at 1.75x, dark and Light, cockpit and plain; no console errors.
   python3 tools/ui-tests/taskAS4_4.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
PJ = json.load(open(os.path.join(ROOT, 'docs', 'alpha-centauri-presets.json'), encoding='utf-8'))
STUB = """window.AS4C=[];const AS4API={live(){},cmd(c,o){AS4C.push([c,o]);return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},on(f){return()=>{}},project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=AS4API;NBE.on=true;NBE.ready=true;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB + "runCommand('inst.acen.add');UI.as4View='plain';renderFx()"); pg.wait_for_timeout(400)
    ok(J("S.tracks[1].inst.iso") == 'Core' and J("as4Tabs().slice(0,4).map(x=>x[0])") == ['Core', 'Hollow', 'Prime', 'Shard'], 'Core, Hollow, Prime and Shard come first, Core is the default')
    groups = J("[...fxin.querySelectorAll('.as4d select[data-s=\"ipre\"] optgroup')].map(g=>[g.label,g.children.length])")
    want = []
    for p in PJ['presets']:
        if not want or want[-1][0] != p['group']: want.append([p['group'], 0])
        want[-1][1] += 1
    ok(groups == [['Basics', 1]] + want, 'the preset menu has AS1\'s groups (%d presets)' % len(PJ['presets']), groups)
    ok(J("[...fxin.querySelectorAll('.as4d select[data-s=\"ipre\"] option')].every(o=>o.title.length>20)"), 'every preset has its plain words as a tooltip')
    bad = []
    for p in PJ['presets']:
        k = J("as4Key(%s)" % json.dumps(p['name']))
        R("instApply(S.tracks[1].inst,%s)" % json.dumps(k))
        I = J("S.tracks[1].inst")
        M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
        exp = dict(PJ['defaults']); exp.update(p['set'])
        lift = J("AS4J.lift||0")  # task AS4 C5: c4.py raises AS1's Levels by 6 dB (AS3 R4b's headroom)
        if lift:
            exp['level'] = max(-24, min(12, exp.get('level', -6) + lift))
            if isinstance(exp.get('b'), dict) and isinstance(exp['b'].get('level'), (int, float)): exp['b'] = dict(exp['b'], level=max(-24, min(12, exp['b']['level'] + lift)))
        for kk, v in exp.items():
            if kk == 'b': v = v or {}
            same = lambda a, c: (abs(a - c) < 1e-9) if isinstance(a, (int, float)) and isinstance(c, (int, float)) else json.dumps(a, sort_keys=True) == json.dumps(c, sort_keys=True)
            if not same(I.get(kk), v) or not same(M.get(kk), v):
                bad.append((p['name'], kk, v, I.get(kk), M.get(kk)))
    ok(not bad, 'every preset applies every value of the json and every value reaches the engine message', bad[:4])
    R("instApply(S.tracks[1].inst,'init')")
    # the Wave note pickers
    ok(not J("!!fxin.querySelector('select[data-as4s=\"w1note\"]')"), 'Wave 1 note is hidden while Wave 1 runs free')
    R("UI.as4Fold={motion:true};S.tracks[1].inst.w1sync='Note';renderFx()"); pg.wait_for_timeout(100)
    pg.select_option('#fxin select[data-as4s="w1note"]', '1/8 dotted')
    ok(J("S.tracks[1].inst.w1note") == '1/8 dotted' and J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst.w1note") == '1/8 dotted', 'with Wave 1 on Note its note picker sets w1note for the engine')
    # a sample dropped on the plain panel
    R("""(()=>{const sr=48000,n=4800,a=new ArrayBuffer(44+n*2),v=new DataView(a),w=(o,s)=>{for(let i=0;i<s.length;i++)v.setUint8(o+i,s.charCodeAt(i))};
      w(0,'RIFF');v.setUint32(4,36+n*2,true);w(8,'WAVE');w(12,'fmt ');v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,1,true);v.setUint32(24,sr,true);v.setUint32(28,sr*2,true);v.setUint16(32,2,true);v.setUint16(34,16,true);
      w(36,'data');v.setUint32(40,n*2,true);for(let i=0;i<n;i++)v.setInt16(44+i*2,Math.round(Math.sin(i/7)*12000),true);
      const f=new File([a],'hull.wav',{type:'audio/wav'}),dt=new DataTransfer();dt.items.add(f);const z=fxin.querySelector('[data-as4drop] .as4body')||fxin.querySelector('[data-as4drop]');
      z.dispatchEvent(new DragEvent('dragover',{bubbles:true,cancelable:true,dataTransfer:dt}));z.dispatchEvent(new DragEvent('drop',{bubbles:true,cancelable:true,dataTransfer:dt}))})()""")
    pg.wait_for_timeout(800)
    I = J("S.tracks[1].inst")
    ok(I.get('iso') == 'sample' and I.get('sname') == 'hull.wav' and I.get('buf'), 'a WAV dropped on the plain panel becomes the isotope', {k: I.get(k) for k in ('iso', 'sname', 'buf')})
    R("S.tracks[1].inst.text='we come in peace';changed(false)")
    r = R("""(async()=>{const p={id:'as4t4',name:'as4',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'as4.421'));const t=K.project.tracks.find(x=>x.inst&&x.inst.preset==='acen');const E=t&&BUFS.get(t.inst.buf);
      return t?{iso:t.inst.iso,sname:t.inst.sname,text:t.inst.text,w1note:t.inst.w1note,len:E&&E.buf?E.buf.length:0}:null})()""")
    ok(r and r['iso'] == 'sample' and r['sname'] == 'hull.wav' and r['text'] == 'we come in peace' and r['w1note'] == '1/8 dotted' and r['len'] > 4000, 'saved as .421 and reopened: the dropped sample, its name, the text and the Wave note come back', r)
    # Preview: a stand-in live voice
    R("window.AS4V=[];nbLiveOk=()=>true;const _vo=voiceOn;voiceOn=function(t,p,v){if(t&&t.inst&&t.inst.preset==='acen'){AS4V.push(['on',p]);return{off(){AS4V.push(['off',p])}}}return _vo.apply(this,arguments)};instApply(S.tracks[1].inst,'hollowlaser')")
    pg.wait_for_timeout(200)
    bt = pg.locator('#fxin .as4d [data-as4h]').first; box = bt.bounding_box()
    pg.mouse.move(box['x'] + 5, box['y'] + 5); pg.mouse.down(); pg.wait_for_timeout(150)
    held = J("AS4_HOOKS.rstat().hear"); pg.mouse.up(); pg.wait_for_timeout(100)
    ok(held and J("AS4V") == [['on', 60], ['off', 60]] and not J("AS4_HOOKS.rstat().hear"), 'Preview holds the preset\'s test note (Hollow Laser: key 60) while pressed and lets go', J("AS4V"))
    bt.focus(); pg.keyboard.down('Enter'); pg.wait_for_timeout(80); pg.keyboard.up('Enter'); pg.wait_for_timeout(80)
    ok(len(J("AS4V")) == 4 and J("S.playing||false") is False, 'Enter on Preview plays and lets go, the transport stays still', J("AS4V"))
    # Render: a stand-in render from 421Thalamus
    n0 = J("S.tracks.length")
    R("window.audiolabDesktop.nativeEngine.bounce=(scene,bufs,o)=>{const sr=48000,L=new Float32Array(sr),Rr=new Float32Array(sr);for(let i=0;i<sr/2;i++)L[i]=Rr[i]=Math.sin(i/9)*.5*(1-i/(sr/2));let key=-1;try{const n=scene.nodes.find(x=>x.inst&&x.inst.preset==='acen');const c=n&&(n.clips||[])[0];key=c&&c.notes?c.notes[0].p:-2}catch(e){}window.AS4X={key,to:o.to,tail:o.tail};return Promise.resolve({ok:true,L,R:Rr,rate:sr})};if(typeof NBEP==='object')NBEP.a=null;true")
    R("fxin.querySelector('.as4d [data-as4b=\"render\"]').click()"); pg.wait_for_timeout(600)
    nt = J("(()=>{const t=S.tracks[2];return t?{kind:t.kind,name:t.name,clips:t.clips.length,dur:t.clips[0]&&t.clips[0].dur}:null})()")
    ok(J("S.tracks.length") == n0 + 1 and nt and nt['kind'] == 'audio' and nt['clips'] == 1 and 0.4 < nt['dur'] < 0.6 and J("(window.AS4X||{}).key") in (60, -2), 'Render puts the trimmed one-shot of the test note on a new audio track under it', (nt, J("window.AS4X||null"), J("AS4_HOOKS.rstat()"), J("[as4Native(),NBE.on,typeof NBX==='object'&&NBX.busy]")))
    R("NBE.on=false;renderFx()"); pg.wait_for_timeout(100)
    n1 = J("S.tracks.length"); rr = R("AS4_HOOKS.render(S.tracks[1])")
    ok(rr is False and J("S.tracks.length") == n1, 'without 421Thalamus Render says so and adds nothing', rr)
    shots = []
    for mode in ('dark', 'light'):
        for view in ('cockpit', 'plain'):
            c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
            p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
            p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
            p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
            p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
            R2 = lambda c: p2.evaluate("c=>AudioLab.run(c)", c)
            if mode == 'light': R2("(()=>{const l=(window.TM_HOOKS&&TM_HOOKS.list?TM_HOOKS.list():[]).find(x=>x.modes&&x.modes.includes('light'));if(l)tmApply(l.id)})()")
            R2(STUB + "runCommand('inst.acen.add');UI.as4View=%s;instApply(S.tracks[1].inst,'deepcurrent');UI.as4Fold={motion:true,tx:true};S.tracks[1].inst.w1sync='Note';renderFx()" % json.dumps(view)); p2.wait_for_timeout(800)
            el = p2.query_selector('#fxin .as4d'); path = os.path.join(OUT, 'as4_c4_%s_%s.png' % (view, mode))
            (el or p2).screenshot(path=path); shots.append(path); p2.screenshot(path=os.path.join(OUT, 'as4_c4_%s_%s_full.png' % (view, mode))); c2.close()
    ok(all(os.path.exists(x) for x in shots), 'screenshots at 2194x1139 at 1.75x, dark and Light, cockpit and plain', shots)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
