#!/usr/bin/env python3
# for: v0.923 (task CT-1)
"""Task CT-1 (tests lane): the Phaser, OTT and De-Esser panels. For each device on its own track, with a stand-in 421Thalamus:
   the preset menu lists every preset; each preset chosen in it sets every value it names, marks itself chosen and reaches the
   engine scene; Undo goes back one preset; every knob and switch set by hand survives packing the song as .421 and reopening
   it, and the reopened scene sends the same values; no console errors.
   python3 tools/ui-tests/taskCT_1.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const CTE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=CTE;NBE.on=true;NBE.ready=true;"""
DEVS = [('phaser', 'Phaser'), ('ott', 'OTT'), ('deess', 'De-Esser')]
FX = "(i=>S.tracks[i].fx[0])"
PCLEAN = "(i=>{const p=JSON.parse(JSON.stringify(S.tracks[i].fx[0].p));for(const k in p)if(k[0]==='_')delete p[k];return p})"
SCN = "(i=>{const id=String(S.tracks[i].id),n=nbScene(false).scene.nodes.find(n=>n.id===id),f=n&&n.fx.find(f=>f.type===S.tracks[i].fx[0].type);if(!f)return null;const p=JSON.parse(JSON.stringify(f.p));for(const k in p)if(k[0]==='_')delete p[k];return p})"
MENU = "(i=>'#fxin .dev[data-id=\"'+S.tracks[i].fx[0].id+'\"] select[data-x=pre]')"
def same(a, b):
    if isinstance(a, (int, float)) and isinstance(b, (int, float)) and not isinstance(a, bool): return abs(a - b) < 1e-9
    return a == b
def diff(a, b): return [k for k in set(a) | set(b) if not same(a.get(k), b.get(k))][:6]

with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': nm, 'preset': 'acid', 'clips': [], 'fx': [{'type': ty}]} for ty, nm in DEVS]})
    pg.wait_for_timeout(500)
    R(STUB)
    ok(J("S.tracks.map(t=>t.fx.map(f=>f.type).join())") == [d[0] for d in DEVS], 'a track each with a Phaser, an OTT and a De-Esser', J("S.tracks.map(t=>t.fx.map(f=>f.type).join())"))
    for i, (ty, nm) in enumerate(DEVS):
        R("selT=S.tracks[%d].id;renderFx()" % i); pg.wait_for_timeout(300)
        menu = J("%s(%d)" % (MENU, i))
        keys = J("Object.keys(FXPRE[%s])" % json.dumps(ty))
        opts = J("[...document.querySelectorAll(%s)].flatMap(s=>[...s.options].map(o=>o.value)).filter(v=>v)" % json.dumps(menu))
        ok(len(keys) > 5 and sorted(opts) == sorted(keys), '%s: the preset menu lists all %d presets' % (nm, len(keys)), (len(opts), len(keys), sorted(set(keys) - set(opts))[:4]))
        bad, prev, last = [], None, None
        R("UNDO.length=0;REDO.length=0")
        for k in keys:
            R("(()=>{const s=document.querySelector(%s);s.value=%s;s.dispatchEvent(new Event('change',{bubbles:true}))})()" % (json.dumps(menu), json.dumps(k)))
            want = J("FXPRE[%s][%s][1]" % (json.dumps(ty), json.dumps(k)))
            got, sc = J("%s(%d)" % (PCLEAN, i)), J("%s(%d)" % (SCN, i))
            wrong = [x for x in want if not same(got.get(x), want[x]) or sc is None or not same(sc.get(x), want[x])]
            if wrong or got.get('pre') != k: bad.append((k, wrong[:3], got.get('pre')))
            prev, last = last, got
            if not R("!!document.querySelector(%s)" % json.dumps(menu)): R("renderFx()"); pg.wait_for_timeout(100)
        ok(not bad, '%s: every preset sets its values, marks itself chosen and reaches the engine scene' % nm, bad[:3])
        R("undo()"); pg.wait_for_timeout(60)
        u = J("%s(%d)" % (PCLEAN, i))
        ok(prev is not None and u == prev, '%s: Undo after the last preset gives the one before it back' % nm, diff(u, prev or {}))
        # every knob and switch by hand: 30 % of the way from the bottom of its range, each switch to its last choice or on
        R("""(i=>{const f=S.tracks[i].fx[0],D=FXDEF[f.type].p;for(const k in D){const r=D[k];f.p[k]=Math.round((r[0]+(r[1]-r[0])*.3)*1000)/1000}
          for(const s of(FXSEL[f.type]||[])){if(s[3]==='chk'||!s[2])f.p[s[0]]=true;else f.p[s[0]]=s[2][s[2].length-1][0]}delete f.p.pre;changed(true)})(%d)""" % i)
    pg.wait_for_timeout(300)
    before = [[J("%s(%d)" % (PCLEAN, i)), J("%s(%d)" % (SCN, i))] for i in range(len(DEVS))]
    for i, (ty, nm) in enumerate(DEVS):
        ok(before[i][0] == before[i][1], '%s: every value set by hand reaches the engine scene' % nm, diff(before[i][0], before[i][1] or {}))
    R("""window.CTK=(async()=>{const p={id:'ct1',name:'ct1',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'ct1.421'));PJ.list.push({id:'ct1b',name:'ct1b',S:K.project,view:K.view});switchProject('ct1b');window.CTDONE=PJ.cur})().catch(e=>{window.CTDONE='err '+e})""")
    pg.wait_for_function("!!window.CTDONE", timeout=60000)
    ok(J("window.CTDONE") == 'ct1b', 'the song packed as .421, unpacked and switched to', J("window.CTDONE"))
    pg.wait_for_timeout(800)
    R('NBE.on=true;NBE.ready=true')
    for i, (ty, nm) in enumerate(DEVS):
        a, s = J("%s(%d)" % (PCLEAN, i)), J("%s(%d)" % (SCN, i))
        ok(J("S.tracks[%d].fx[0].type" % i) == ty and a == before[i][0], '%s: reopened, every knob and switch has its value' % nm, diff(a, before[i][0]))
        ok(s == before[i][1], '%s: reopened, the engine scene gets the same values' % nm, diff(s or {}, before[i][1] or {}))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
