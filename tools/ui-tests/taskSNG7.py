#!/usr/bin/env python3
# for: task SNG7
"""Task SNG7 (Sing on the Push 1): a fake microphone sings; a simulated Push 1 shows what Sing plays at the end of its 4th line and
   lights the pads of the notes Sing plays (with the harmony).  python3 tools/ui-tests/taskSNG7.py [index.html] [out dir]"""
import sys, os, json, subprocess, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
TMP = tempfile.mkdtemp(); WAV = os.path.join(TMP, 'sung.wav')
subprocess.check_call(['node', os.path.join(HERE, '..', 'sing', 'make_wav.js'), WAV, 'high clean', '0'])
ARGS[:] = list(ARGS) + ['--use-fake-ui-for-media-stream', '--use-fake-device-for-media-stream', '--use-file-for-fake-audio-capture=' + WAV]
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&!(t.inst&&t.inst.preset==='drums'))||S.tracks.find(t=>t.kind==='inst');window.__t=t;const f=mkFx('sing');t.fx.unshift(f);window.__f=f;f.p.harm='35';selT=t.id;changed(false);renderFx();"
      "const pf=CTL.profs.find(p=>p.id==='push1');CTL.sysex=true;window.__out=[];const d={id:'push-sng7',name:'Ableton Push Live Port',prof:pf,out:{send(a){window.__out.push([...a])}}};CTL.devs.set(d.id,d);pf.attach(d);window.__d=d;"
      "window.__lines=[];const _l=p1Line;})()")
    pg.wait_for_timeout(800)
    ok(R("!!__d.p1&&p1Track().includes(__t)"), 'the simulated Push plays the Sing track')
    pg.evaluate('s=>document.querySelector(s).click()', '.dev[data-id="%s"] [data-nact=live]' % R("__f.id"))
    pg.wait_for_function("()=>AudioLab.run('!!(SGD.cur&&SGD.cur.hh&&SGD.cur.hh.length)')", timeout=20000)
    st = J("(()=>{const C=SGD.cur,L=__d.p1.disp[3],lit=[];for(let y=0;y<8;y++)for(let x=0;x<8;x++){const n=36+y*8+x,p=p1Pad(x,y,p1S());if(__d.p1.led.get(n)===(p1Col(__t.color)===21?3:21))lit.push(p.m)}return{L,q:C.q,hh:C.hh.map(x=>x.q),lit:[...new Set(lit)]}})()")
    ok(st['L'][51:].startswith('Sing ') and '+2' in st['L'][51:], "the 4th line ends with what Sing plays: '%s'" % st['L'][51:].strip(), st['L'])
    want = set([st['q']] + st['hh']); onpad = set(st['lit'])
    ok(onpad and onpad <= want, 'the pads of the sung note and its harmony light up', st)
    ok(len(st['L']) == 68 and st['L'][:51].strip() != '', 'the rest of the line stays as it was', st['L'][:51])
    pg.evaluate('s=>document.querySelector(s).click()', '.dev[data-id="%s"] [data-nact=live]' % R("__f.id")); pg.wait_for_timeout(400)
    L = R("__d.p1.disp[3]")
    ok('Sing' not in L, 'Listen off: the line is the Push\'s own again', L)
    ok(R("SG7.notes.size===0"), 'Listen off: no Sing pads lit')
    bad = [l for l in logs if 'Failed to load resource' not in l]
    ok(not bad, 'no console errors', bad)
    b.close()
print('FAILED' if FAIL else 'all %d ok' % N[0]); sys.exit(1 if FAIL else 0)
