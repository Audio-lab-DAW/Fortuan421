#!/usr/bin/env python3
# for: task BH4
"""Task BH4 P1: Black Hole ('bhole'), the page side. With a stand-in 421Thalamus: the device is in the effects list after Echo Tape
   with its icon; every id of docs/black-hole-device.md section 4 is in a new device with the contract's range and default; every id
   reaches the engine message (nbFx); a knob change reaches it; Set B and A/B (and their commands) work; the song saved as .421 and
   reopened keeps every value and State B; the note 'Plays in 421Thalamus only' when the web engine plays; no console errors.
   python3 tools/ui-tests/taskBH4_1.py [index.html] [out dir]"""
import sys, os, json, re
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
HERE = os.path.dirname(os.path.abspath(__file__))
DOC = open(os.path.join(HERE, '..', '..', 'docs', 'black-hole-device.md'), encoding='utf-8').read()
# the contract table: rows '| section | ids | name | range | default |'
sec = DOC.split('## 4. Parameters')[1].split('## 5.')[0]
ROWS = []
for ln in sec.splitlines():
    c = [x.strip() for x in ln.strip().strip('|').split('|')]
    if len(c) == 5 and c[1] and c[1] != 'id' and not c[1].startswith('-'):
        ROWS.append(c)
NUMS, SWS = {}, {}
for c in ROWS:
    ids = [x.strip() for x in c[1].split(',')]; defs = [x.strip() for x in c[4].split(',')]
    rng = re.findall(r'(-?[\d.]+)\.\.(-?[\d.]+)', c[3])
    ri = 0
    for k, i in zip(ids, range(len(ids))):
        d = defs[i] if i < len(defs) else defs[-1]
        if re.fullmatch(r'-?[\d.]+', d) and rng and not ('0/1' in c[3] and not rng):
            r = rng[min(ri, len(rng) - 1)]; ri += 1; NUMS[k] = (float(r[0]), float(r[1]), float(d))
        else:
            SWS[k] = d
for k in ('blue', 'hout', 'shold', 'smute'):  # 0/1 switches
    NUMS.pop(k, None); SWS[k] = '0'
STUB = """window.BHC=[];const BHAPI={live(){},cmd(c,o){BHC.push([c,o]);return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){BHC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=BHAPI;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    ok(len(NUMS) >= 50 and len(SWS) >= 20, 'the contract table was read', (len(NUMS), len(SWS)))
    ok(R("!!FXDEF.bhole&&FXDEF.bhole.name==='Black Hole'&&!!FXIC.bhole"), 'Black Hole is a device with its own icon')
    cat = J("(FXCAT.find(x=>x[0]==='Space & time')||[0,[]])[1]")
    ok('bhole' in cat and 'etape' in cat and cat.index('bhole') == cat.index('etape') + 1, "in 'Space & time' right after Echo Tape", cat)
    ok(J("FXDESC.bhole").endswith('Plays in 421Thalamus only (desktop app); the web engine lets the sound through.'), 'the web engine: the description says it plays in 421Thalamus only', J("FXDESC.bhole"))
    # a new device: every id with the contract's range and default
    R("selT=S.tracks[0].id;window.BHF=bhAdd()")
    P = J("BHF.p"); D = J("FXDEF.bhole.p")
    bad = []
    for k, (lo, hi, d) in NUMS.items():
        if k not in D or abs(D[k][0] - lo) > 1e-9 or abs(D[k][1] - hi) > 1e-9 or abs(D[k][2] - d) > 1e-9 or abs(P.get(k, 1e9) - d) > 1e-9: bad.append((k, D.get(k), (lo, hi, d)))
    for k, d in SWS.items():
        v = P.get(k, None)
        if k == 'b':
            if v != {}: bad.append((k, v))
        elif d == '0':
            if v not in (False, 0): bad.append((k, v))
        elif str(v) != d: bad.append((k, v, d))
    ok(not bad, 'every id of the contract, with its range and default (%d knobs, %d switches)' % (len(NUMS), len(SWS)), bad[:6])
    # the engine message
    R(STUB + "NBE.on=true;NBE.ready=true")
    ok(J("FXDESC.bhole").endswith('Plays in 421Thalamus.'), '421Thalamus on: the description says it plays there')
    M = J("nbFx(S.tracks[0].fx).find(x=>x.type==='bhole')")
    miss = [k for k in list(NUMS) + list(SWS) if k not in (M or {}).get('p', {})]
    ok(M and not miss, 'every id reaches the engine message (nbFx)', miss[:6])
    R("BHF.p.mass=120;BHF.p.trig='Sidechain';changed(false)")
    M = J("nbScene(true).scene.nodes[0].fx.find(x=>x.type==='bhole').p")
    ok(M['mass'] == 120 and M['trig'] == 'Sidechain', 'a knob and a switch change reach the scene', (M['mass'], M['trig']))
    # Set B, A/B, the commands
    ok(J("xtCommandId('fx.blackHole.add')") == 'fx.blackHole.add' and J("!!xtCommands().get('fx.blackHole.ab')"), 'the commands are registered (fx.blackHole.add, setB, ab)')
    R("BHF.p.shift=19;runCommand('fx.blackHole.setB')")
    B = J("BHF.p.b")
    ok(B.get('shift') == 19 and B.get('mass') == 120 and 'morph' not in B and 'b' not in B and B.get('trig') == 'Sidechain', 'Set B stores every knob and switch (not Morph, not B)', {k: B.get(k) for k in ('shift', 'mass', 'trig')})
    R("runCommand('fx.blackHole.ab')"); m1 = J("BHF.p.morph"); R("runCommand('fx.blackHole.ab')"); m2 = J("BHF.p.morph")
    ok(m1 == 100 and m2 == 0, 'A/B jumps Morph to 100 % and back to 0', (m1, m2))
    n0 = J("S.tracks[0].fx.length"); R("runCommand('fx.blackHole.add')")
    ok(J("S.tracks[0].fx.length") == n0 + 1 and J("S.tracks[0].fx.slice(-1)[0].type") == 'bhole', 'fx.blackHole.add puts one on the selected track')
    R("S.tracks[0].fx.pop();changed(true)")
    # saved as .421 and reopened
    R("BHF.p.hnote='1/16';BHF.p.hsync='Dotted';BHF.p.blue=true;BHF.p.morph=37;changed(false)")
    want = J("BHF.p")
    r = R("""(async()=>{const p={id:'bh4test',name:'bh4',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'bh4.421'));const f=K.project.tracks[0].fx.find(x=>x.type==='bhole');return f?f.p:null})()""")
    diff = [k for k in want if json.dumps(want[k], sort_keys=True) != json.dumps((r or {}).get(k), sort_keys=True)]
    ok(r and not diff, 'saved as .421 and reopened: every value and State B come back', diff[:6])
    # the picture: draws, and says 421Thalamus only when the web engine plays
    R("NBE.on=false")
    px = J("""(()=>{const c=document.createElement('canvas');c.width=600;c.height=260;const g=c.getContext('2d');bhDrawP1(g,600,260,BHF);
      const d=g.getImageData(0,0,600,260).data;let n=0;for(let i=0;i<d.length;i+=4)if(d[i]+d[i+1]+d[i+2]>200)n++;return n})()""")
    ok(px > 200, 'the resting picture draws (shadow, ring, read-outs, the 421Thalamus note)', px)
    ok(J("fmt(-90,'bh:off')") == 'off' and J("fmt(100,'bh:inf')") == 'infinite' and J("fmt(1.5,'rx')") == '1.50×' and J("fmt(3,'ms')") == '3 ms', 'the new units read right; the shared ones unchanged')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
