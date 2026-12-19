#!/usr/bin/env python3
# for: task SNG6
"""Task SNG6 (Sing's Drums mode): a fake microphone beatboxes kick, hat, snare, hat, kick, hat, snare, open hat (taskVX_3's sounds);
   Sing in Drums plays the track's drum pads with General MIDI notes, records them into the take, plays no pitched notes and does not
   ask 421Thalamus to hear the voice.  python3 tools/ui-tests/taskSNG6.py [index.html] [out dir]"""
import sys, os, json, wave, struct, math, random, tempfile
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
sr = 48000; TMP = tempfile.mkdtemp(); rnd = random.Random(5)
def hit(kind, d=.3):
    n = int(d*sr); o = []; ph = 0; a = b = c = e = 0.0
    for i in range(n):
        t = i/sr; z = rnd.uniform(-1, 1); y = 0.0
        if kind == 'K':
            ph += 2*math.pi*75*(1+1.8*math.exp(-t/.007))/sr; a += .06*(z-a); y = math.sin(ph)*math.exp(-t/.07) + a*2.5*math.exp(-t/.005)
        elif kind == 'S':
            a += .5*(z-a); hp = a-b; b += .1*(a-b); y = hp*2*math.exp(-t/.085) + .3*math.sin(2*math.pi*215*t)*math.exp(-t/.03)
        else:
            h1 = z-c; c = z; h2 = h1-e; e = h1; y = h2*.33*min(1, t/.0015)*math.exp(-t/(.26 if kind == 'O' else .018))
        o.append(.5*y + rnd.uniform(-1, 1)*3e-4)
    return o
def wav(name, x):
    fn = os.path.join(TMP, name)
    with wave.open(fn, 'wb') as f:
        f.setnchannels(1); f.setsampwidth(2); f.setframerate(sr)
        f.writeframes(b''.join(struct.pack('<h', int(max(-1, min(1, v))*32767)) for v in x))
    return fn
PAT = 'KHSHKHSO'
x = [0.0]*int(.5*sr)
for _ in range(6):
    for k in PAT: x += hit(k)
BB = wav('beatbox.wav', x)
ARGS[:] = ARGS + ['--use-fake-ui-for-media-stream', '--use-fake-device-for-media-stream', '--use-file-for-fake-audio-capture='+BB]
GM = {36: 'K', 42: 'H', 38: 'S', 46: 'O', 39: 'S', 37: 'S', 45: 'K'}
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    pg.set_viewport_size({'width': 2600, 'height': 1000})
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.inst&&t.inst.preset==='drums')||S.tracks.find(t=>t.kind==='inst');window.__t=t;const f=mkFx('sing');t.fx.unshift(f);window.__f=f;selT=t.id;changed(false);renderFx();"
      "window.__on=[];const _v=voiceOn;voiceOn=function(t,p,v){if(t===window.__t)window.__on.push({p,v});return _v.apply(this,arguments)}})()")
    pg.wait_for_timeout(500)
    D = '.dev[data-id="%s"]' % R("__f.id")
    ok(pg.locator(D + ' .phglob select[data-x=mode]').count() == 1, 'Mode menu at the top of the Sing column')
    ok(R("FXPRE.sing.beatbox[1].mode==='drums'&&FXPRE.sing.default[1].mode==='melody'"), 'Beatbox drums preset; the others stay Melody')
    pg.select_option(D + ' select[data-x=mode]', 'drums'); pg.wait_for_timeout(200)
    pg.click(D + ' [data-nact=live]'); pg.wait_for_timeout(1500)
    ok(R("!!SG6.node&&SGD.f===__f"), 'Drums opens the hit finder on the microphone')
    ok(R("sg3Want(__t)===false"), '421Thalamus is not asked to hear the voice in Drums')
    R("__on.length=0"); pg.wait_for_timeout(5000)
    on = J("__on"); ps = [x['p'] for x in on]
    ok(len(ps) >= 12 and all(p in GM for p in ps), 'every hit plays a General MIDI drum note, no pitched notes (%d hits)' % len(ps), ps[:16])
    sym = ''.join(GM[p] for p in ps)
    PATX = PAT * 8; best = max(sum(1 for a, c in zip(sym, PATX[k:]) if a == c) for k in range(len(PAT)))
    ok(best >= .7 * len(sym), 'the pads follow the beatboxed pattern', (sym, best))
    ok(all(.05 <= x['v'] <= 1 for x in on), 'velocity from the hit, 0.05 to 1')
    R("__t.arm=true;REC.notes=new Map();REC.on=true;play.on=true;play.counting=false"); pg.wait_for_timeout(2500)
    L = J("(REC.notes.get(__t.id)||[]).map(n=>n.p)")
    ok(len(L) >= 4 and all(p in GM for p in L), 'armed and recording: the hits go into the take', L[:8])
    R("REC.on=false;play.on=false;__t.arm=false")
    ok(R("SG6.on.length<=2"), 'drum notes end by themselves (no hanging notes)', R("SG6.on.length"))
    pg.evaluate('d=>document.querySelector(d).scrollIntoView({inline:"end",block:"nearest"})', D); pg.wait_for_timeout(300)
    pg.locator(D).screenshot(path=os.path.join(OUT, 'sng6_drums.png'))
    pg.select_option(D + ' select[data-x=mode]', 'melody'); pg.wait_for_timeout(600)
    ok(R("SG6.node===null"), 'back to Melody closes the hit finder')
    pg.click(D + ' [data-nact=live]'); pg.wait_for_timeout(300)
    ok(R("SGD.f===null&&SG6.node===null"), 'Listen off stops everything')
    bad = [l for l in logs if 'Failed to load resource' not in l]
    ok(not bad, 'no console errors', bad)
    b.close()
print('FAILED' if FAIL else 'all %d ok' % N[0]); sys.exit(1 if FAIL else 0)
