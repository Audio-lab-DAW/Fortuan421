#!/usr/bin/env python3
# for: v0.904 (task API-36; API 7 Dec: no index.html commit names API-36, so the gate skipped this test)
"""Task API 36: the three new devices survive Duplicate track and Undo. Black Hole (on a track), Quasar and Proxima Centauri with
   every number changed from its default, State B set and (Proxima) a dropped sample: Duplicate track gives a copy with the same
   values, State B and sample; the copy's engine message (nbScene, stand-in 421Thalamus) carries the same values as the original's;
   (the copy gets the Hi-Fi field 'quality' of a new device, lane SQ's rule, so that field is left out, and so is the Black Hole's 'dshow', 1 only for the shown track); a knob change on the copy leaves the original alone; Undo brings the knob back and Redo applies it again;
   Copy device / Paste device puts the same Black Hole (values, State B, engine message) on the Quasar track and Undo takes it away;
   the song saved as .421 and reopened (the sample dropped from memory first) gives both Proxima tracks the shared sample; no console errors.
   python3 tools/ui-tests/taskAPI_36.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
# change every number by a small step inside its range (FXDEF ranges for the effect; for instruments a nudge that stays valid)
NUDGE = """(o,D)=>{let n=0;for(const k in o){const v=o[k];if(typeof v!=='number'||k==='buf')continue;const r=D&&D[k];
  if(r&&r[1]>r[0]){o[k]=v+(r[1]-r[0])*.1<=r[1]?v+(r[1]-r[0])*.1:v-(r[1]-r[0])*.1}else o[k]=v===0?1:v*.9;n++}return n}"""
DROP = lambda o: {k: v for k, v in (o or {}).items() if k not in ('id', 'name', 'tid', 'track', 'quality', 'dshow')}
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("selT=S.tracks[0].id;window.APF=bhAdd();window.APN=" + NUDGE)
    n = J("APN(APF.p,FXDEF.bhole.p)")
    R("bhSetB(APF)")
    R("window.APQ=qsAdd();window.APA=as4Add()")
    nq = J("APN(APQ.inst,null)"); na = J("APN(APA.inst,null)")
    R("selT=APQ.id;runCommand('inst.quasar.setB');selT=APA.id;runCommand('inst.acen.setB')")
    R("(()=>{ensureCtx();const B=ctx.createBuffer(1,4800,48000);const d=B.getChannelData(0);for(let i=0;i<d.length;i++)d[i]=Math.sin(i/7)*.5;const id=addBuf(B);const I=APA.inst;I.buf=id;I.sname='zap.wav';I.iso='sample';changed(false)})()")
    ok(n >= 40 and nq >= 30 and na >= 30, 'numbers changed from their defaults (Black Hole, Quasar, Proxima)', (n, nq, na))
    ok(J("!!(APF.p.b&&Object.keys(APF.p.b).length&&APQ.inst.b&&Object.keys(APQ.inst.b).length&&APA.inst.b&&Object.keys(APA.inst.b).length)"), 'State B is set on all three')
    for name, tr in (('Black Hole track', 'S.tracks[0]'), ('Quasar', 'APQ'), ('Proxima Centauri', 'APA')):
        R("window.APO=%s;dupTrack(APO);window.APC=S.tracks[S.tracks.indexOf(APO)+1]" % tr)
        same = J("(()=>{const W=i=>{const o=Object.assign({},i);delete o.quality;return JSON.stringify(Object.keys(o).sort().map(k=>[k,o[k]]))};return W(APO.inst)===W(APC.inst)})()&&JSON.stringify(APO.fx.map(f=>[f.type,f.p]))===JSON.stringify(APC.fx.map(f=>[f.type,f.p]))&&APC.id!==APO.id")
        ok(same, name + ': the copy has the same values and State B')
        sc = J("(()=>{const N=nbScene(true).scene.nodes,f=t=>N.find(n=>n.id===String(t.id));return [f(APO),f(APC)]})()")
        o, c = sc
        ok(o and c and json.dumps(DROP(o.get('inst')), sort_keys=True) == json.dumps(DROP(c.get('inst')), sort_keys=True)
           and json.dumps([DROP(x.get('p')) for x in o.get('fx', [])], sort_keys=True) == json.dumps([DROP(x.get('p')) for x in c.get('fx', [])], sort_keys=True),
           name + ': the copy reaches the engine message with the same values', (bool(o), bool(c)))
        if name == 'Proxima Centauri':
            ok(c and c['inst'].get('iso') == 'sample' and c['inst'].get('sfile'), 'Proxima copy: the dropped sample goes along (sfile)', c and c['inst'].get('sfile'))
        # a knob on the copy, then Undo and Redo
        key, path = ('mass', "fx.find(f=>f.type==='bhole').p") if name == 'Black Hole track' else (None, 'inst')
        if not key:
            key = J("Object.keys(APC.inst).find(k=>typeof APC.inst[k]==='number'&&k!=='buf')")
        R("window.APK=%s;window.APV0=APC.%s[APK];pushUndo();APC.%s[APK]=APV0+1;changed(false)" % (json.dumps(key), path, path))
        ok(J("APO.%s[APK]!==APC.%s[APK]" % (path, path)), name + ': a knob on the copy leaves the original alone (' + key + ')')
        cid = J("APC.id")
        R("undo()")
        ok(J("S.tracks.find(t=>t.id===%s).%s[APK]===APV0" % (json.dumps(cid), path)), name + ': Undo brings the knob back')
        R("redo()")
        ok(J("S.tracks.find(t=>t.id===%s).%s[APK]===APV0+1" % (json.dumps(cid), path)), name + ': Redo applies it again')
        R("window.APQ=S.tracks.find(t=>t.id===APQ.id);window.APA=S.tracks.find(t=>t.id===APA.id)")
    # Copy device / Paste device (the device menu's cloneFx) of the Black Hole onto the Quasar track, then Undo
    R("window.APQ=S.tracks.find(t=>t.id===APQ.id);window.APS=S.tracks[0].fx.find(f=>f.type==='bhole');DEVCLIP=cloneFx(APS);pushUndo();APQ.fx.push(cloneFx(DEVCLIP));changed(true)")
    pp = J("(()=>{const f=APQ.fx.find(f=>f.type==='bhole');return f?[f.id!==APS.id,JSON.stringify(f.p)===JSON.stringify(APS.p)]:null})()")
    ok(pp == [True, True], 'Black Hole pasted on the Quasar track: a new device with the same values and State B', pp)
    m = J("(()=>{const n=nbScene(true).scene.nodes.find(n=>n.id===String(APQ.id));const f=n&&(n.fx||[]).find(x=>x.type==='bhole');return f?f.p:null})()")
    src_p = J("APS.p")
    ok(m is not None and all(json.dumps(m.get(k)) == json.dumps(v) for k, v in src_p.items() if k != 'dshow'), 'the pasted Black Hole reaches the engine message with the same values', m is not None)
    R("undo()")
    ok(J("!S.tracks.find(t=>t.id===APQ.id).fx.some(f=>f.type==='bhole')"), 'Undo takes the pasted Black Hole away again')
    # the song with both Proxima tracks (one shared sample) saved as .421 and reopened, with the sample gone from memory first
    r = R("""(async()=>{const p={id:'api36',name:'api36',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const id=APA.inst.buf;BUFS.delete(id);const K=await unpackProject(new File([blob],'api36.421'));
      const T=K.project.tracks.filter(x=>x.inst&&x.inst.preset==='acen');return T.map(t=>{const E=BUFS.get(t.inst.buf);return [t.inst.sname,E&&E.buf?E.buf.length:0]})})()""")
    ok(len(r) == 2 and all(x == ['zap.wav', 4800] for x in r), 'saved and reopened: both Proxima tracks get the shared sample back from the file', r)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
