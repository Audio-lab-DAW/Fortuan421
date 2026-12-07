#!/usr/bin/env python3
# for: v0.908 (task API-113)
"""Task API-113: 'Bounce to new audio track' on Quasar and Proxima Centauri with 421Thalamus on goes through the engine's bounce (a stand-in
   that answers with a known sound): its scene holds the instrument and note, a new audio track right after it holds that sound, the original
   is muted (not deleted), the 421Thalamus scene plays the new track's audio clip and the muted original at volume 0; Undo takes it back.
   python3 tools/ui-tests/taskAPI_113.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.APB=[];const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},
  bounce(sc,bufs,o){APB.push(JSON.parse(JSON.stringify(sc)));const n=Math.round(((o.to-o.from)*60/sc.bpm+(o.tail||0))*o.rate),L=new Float32Array(n),R=new Float32Array(n);
    for(let i=0;i<n;i++){L[i]=.25*Math.sin(i*.05);R[i]=-L[i]}return Promise.resolve({ok:true,L,R,rate:o.rate,frames:n})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
PK = "(t=>{const c=t.clips[0],B=c&&srcView(c);let pk=0;if(B&&B.buf)for(let i=0;i<B.buf.numberOfChannels;i++){const d=B.buf.getChannelData(i);for(let j=0;j<d.length;j++)pk=Math.max(pk,Math.abs(d[j]))}return +pk.toFixed(3)})"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("NBE.on=true;NBE.ready=true;window.APQ=qsAdd();window.APA=as4Add();"
      "APQ.clips=[{id:rid(),name:'q',start:0,len:2,off:0,notes:[{p:48,s:0,l:1,v:.8}]}];APA.clips=[{id:rid(),name:'a',start:0,len:2,off:0,notes:[{p:50,s:0,l:1,v:.85}]}];changed(false);"
      "window.IDS={q:APQ.id,a:APA.id}")
    for k, nm, pre, p in (('q', 'Quasar', 'quasar', 48), ('a', 'Proxima Centauri', 'acen', 50)):
        T = "S.tracks.find(t=>t.id===IDS.%s)" % k
        n0 = J("S.tracks.length")
        R("APB.length=0;window.APDONE=0;bounceTrack(%s).then(()=>APDONE=1,e=>APDONE=String(e))" % T)
        pg.wait_for_function("window.APDONE!==0", timeout=240000)
        sc = J("APB.map(s=>s.nodes.map(n=>[n.inst&&n.inst.preset,(n.clips||[]).flatMap(c=>c.notes.map(x=>x.p))]))")
        ok(len(sc) >= 1 and [pre, [p]] in sc[0], nm + ': the bounce went through the engine with the instrument and its note', sc)
        nt = "S.tracks[S.tracks.indexOf(%s)+1]" % T
        ok(J("S.tracks.length") == n0 + 1 and J("%s.kind" % nt) == 'audio' and J(PK + "(%s)" % nt) >= .24, nm + ": a new audio track right after it holds the engine's sound", [J("S.tracks.length"), J("%s.kind" % nt), J(PK + "(%s)" % nt)])
        ok(J("%s.mute" % T) is True, nm + ': the original is muted, not deleted')
        nd = J("(()=>{const sc=nbScene(false).scene,f=id=>sc.nodes.find(n=>n.id===String(id));const a=f(%s.id),o=f(IDS.%s);return[a&&a.kind,a&&(a.aclips||[]).length,o&&o.vol]})()" % (nt, k))
        ok(nd == ['audio', 1, 0], nm + ': the scene plays the bounced audio clip; the muted original at volume 0', nd)
        R("undo()"); pg.wait_for_timeout(300)
        ok(J("S.tracks.length") == n0 and J("%s.mute" % T) is False, nm + ': Undo removes the bounced track and unmutes the original', [J("S.tracks.length"), J("%s.mute" % T)])
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
