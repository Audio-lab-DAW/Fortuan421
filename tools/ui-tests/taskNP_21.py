#!/usr/bin/env python3
# for: task NP 21
"""Task NP 21 (lane V): the frames of user and script devices and script instruments read 421Brain. With a stand-in 421Brain
   (it answers commands and lets the test deliver {"ev":"xsg"} lines): the scene's script device carries sid and tp 0, drawing its
   display taps it (tp 1 through the live knob path, no reload), the engine's lines then draw the display (the scope or spectrum
   from the snapshot, the safety line "Muted until you press Reset safety", the script's Live cost); a script instrument carries
   sid and _tp, its display shows the engine's voices; when a display is not drawn for 1.5 s its tap goes back to 0; with no
   lines (an older engine) the display is drawn as before; engine off: nothing.
   python3 tools/ui-tests/taskNP_21.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
EX = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'extension-lab', 'examples')
CLIP = open(os.path.join(EX, 'clip.alscript'), encoding='utf-8').read()
BELL = open(os.path.join(EX, 'bell.alscript'), encoding='utf-8').read()
STUB = """window.NPLOG=[];window.NPEV=[];window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},cmd(c,o){NPLOG.push([c,o]);return Promise.resolve({ok:true})},on(f){NPEV.push(f);return()=>{const i=NPEV.indexOf(f);if(i>=0)NPEV.splice(i,1)}}};
  NBE.ready=true;NBE.on=true;window.npFire=e=>{for(const f of NPEV.slice())f(e)}"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Gtr', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    R("ensureCtx()")
    ok(R("typeof npSgDraw==='function'&&typeof NP_SG==='object'"), 'the block is in the page')
    ty = J("xtuAdd(xtScWrap(%s,'clip.alscript'),true)" % json.dumps(CLIP))
    R("const t=S.tracks[0];t.fx.push(mkFx(%s));changed()" % json.dumps(ty))
    fid = J("S.tracks[0].fx[0].id")
    p = J("nbScene().scene.nodes[0].fx[0].p")
    ok(p.get('sid') == str(fid) and p.get('tp') == 0, 'the script device carries its id (sid) and tp 0', {k: p.get(k) for k in ('sid', 'tp')})
    R("NBP.skLite=nbSkel(nbScene(true).scene);NBP.vals=nbVals(nbScene(true).scene);NBP.busy=false;NPLOG.length=0")
    # its display is drawn (an offscreen canvas): no engine lines yet, so lane H's drawing as before, and the tap goes on
    R("window.npCv=document.createElement('canvas');npCv.width=420;npCv.height=140;window.npG=npCv.getContext('2d');window.npTx=[];{const o=npG.fillText.bind(npG);npG.fillText=(s,x,y)=>{npTx.push(String(s));return o(s,x,y)}}")
    R("npTx.length=0;VIZX[%s](npG,420,140,S.tracks[0].fx[0])" % json.dumps(ty))
    pg.wait_for_timeout(300)
    sent = J("NPLOG.filter(x=>x[0]==='params').map(x=>JSON.parse(x[1].list)).flat().filter(e=>e.k==='fx')")
    ok(sent and sent[-1]['p'].get('tp') == 1 and sent[-1]['p'].get('sid') == str(fid), 'drawing the display taps it: tp 1 by the live knob path', sent[-1]['p'].get('tp') if sent else sent)
    ok(J("nbSkel(nbScene(true).scene)===NBP.skLite"), 'the tap keeps the structure (no reload)')
    ok(J("NPEV.length") >= 1, 'the page listens to the engine\'s lines')
    # lines from the engine: a sine snapshot, held by the safety stage, the script's cost
    R("npFire({ev:'xsg',d:%s,gr:.5,nan:0,trips:3,muted:1,held:1,off:0,cpu:.031,voices:0,sr:48000,w:Array.from({length:512},(_,i)=>.5*Math.sin(i/512*2*Math.PI*8))})" % json.dumps(str(fid)))
    R("npTx.length=0;VIZX[%s](npG,420,140,S.tracks[0].fx[0])" % json.dumps(ty))
    tx = J("npTx")
    ok('Muted until you press Reset safety' in tx, 'the engine\'s safety state is shown: held until Reset safety', tx[:6])
    ok(any(t.startswith('3.1%') for t in tx), 'the script\'s Live cost is the engine\'s (3.1%)', [t for t in tx if '%' in t])
    ok(not any('Play the song' in t for t in tx), 'no "Play the song to see the sound" while 421Brain plays')
    sp = J("(()=>{const s=NP_SG.st.get(%s),f=new Float32Array(256);npSgFft(s,f);let k=0;for(let i=1;i<256;i++)if(f[i]>f[k])k=i;return{k,db:f[k],n:f.length}})()" % json.dumps(str(fid)))
    ok(sp['db'] > -12 and sp['db'] < 0, 'the spectrum from the snapshot: the sine\'s peak at its level', sp)
    R("npFire({ev:'xsg',d:%s,gr:1,nan:0,trips:0,muted:0,held:0,off:1,cpu:0,voices:0})" % json.dumps(str(fid)))
    R("npTx.length=0;VIZX[%s](npG,420,140,S.tracks[0].fx[0])" % json.dumps(ty))
    ok(any('Switched off' in t for t in J("npTx")), 'the engine switched the script off (too slow): said as on the page')
    # a script instrument
    k2 = J("XT_HOOKS.userDevices.add(XT_HOOKS.scripts.wrap(%s,'bell.alscript'))" % json.dumps(BELL))
    R("const t=mkTrack('inst',%s,'Bell');t.clips=[];S.tracks.push(t);changed(true)" % json.dumps(k2))
    I = J("nbScene().scene.nodes[1].inst")
    ok(I.get('preset') == 'xsi' and isinstance(I.get('sid'), str) and I['sid'].startswith('i') and I.get('_tp') == 0, 'the script instrument carries sid and _tp 0', {k: I.get(k) for k in ('sid', '_tp')})
    R("NBP.skLite=nbSkel(nbScene(true).scene);NBP.vals=nbVals(nbScene(true).scene);NBP.busy=false;NPLOG.length=0")
    R("npTx.length=0;xsiDraw(npG,380,96,S.tracks[1].inst)")
    pg.wait_for_timeout(300)
    sent = J("NPLOG.filter(x=>x[0]==='params').map(x=>JSON.parse(x[1].list)).flat().filter(e=>e.k==='inst')")
    ok(sent and sent[-1]['p'] == {'_tp': 1}, 'drawing it sends _tp 1 only', sent)
    R("npFire({ev:'xsg',d:%s,gr:1,nan:0,trips:0,muted:0,held:0,off:0,cpu:.004,voices:3,sr:48000,w:Array(512).fill(.1)})" % json.dumps(I['sid']))
    R("npTx.length=0;xsiDraw(npG,380,96,S.tracks[1].inst)")
    ok('3 voices sounding' in J("npTx"), 'its display shows the engine\'s voices', J("npTx")[:4])
    # not drawn for 1.5 s: the tap goes back to 0
    R("NPLOG.length=0")
    pg.wait_for_timeout(2400)
    tpi = J("nbScene().scene.nodes[1].inst._tp")
    tpf = J("nbScene().scene.nodes[0].fx[0].p.tp")
    ok(tpi == 0 and not J("NP_SG.tap.has(%s)" % json.dumps(I['sid'])), 'the instrument\'s display not drawn for 1.5 s: _tp back to 0', tpi)
    ok(tpf == 1, 'the device whose panel is on screen (the selected track) stays tapped', tpf)
    # an older engine (no lines for 3 s): drawn as before
    R("NP_SG.st.clear();npTx.length=0;VIZX[%s](npG,420,140,S.tracks[0].fx[0])" % json.dumps(ty))
    ok(not any('Muted until' in t for t in J("npTx")), 'no lines: the display as before')
    R("NBE.on=false;NPLOG.length=0;npTx.length=0;VIZX[%s](npG,420,140,S.tracks[0].fx[0]);nbKnobs()" % json.dumps(ty))
    pg.wait_for_timeout(200)
    ok(J("NPLOG.length") == 0, 'engine off: nothing is sent')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
