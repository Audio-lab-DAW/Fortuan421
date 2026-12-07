#!/usr/bin/env python3
# for: v0.907 (task API-96)
"""Task API-96: whole Quasar and Proxima Centauri tracks copied (no clip selected, arrangement focused: clipCopy takes the
   track) in song 1 and pasted (clipPaste) into song 2: each lands with every value, its clip and notes, fresh track/clip ids;
   song 2's stand-in 421Thalamus scene has a node with the instrument and the clip; song 1 is unchanged; no console errors. (Keys starting with '_' are drawing caches, e.g. lane A's _dsAo, not compared.)
   python3 tools/ui-tests/taskAPI_96.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
STRIP = "(t=>{const c=JSON.parse(JSON.stringify(t));delete c.id;delete c.lfArt;for(const k in c)if(k[0]==='_')delete c[k];(c.fx||[]).forEach(f=>delete f.id);(c.clips||[]).forEach(k=>delete k.id);return JSON.stringify(c)})"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("PJ.list.push({id:'api96a',name:'api96a',S:JSON.parse(JSON.stringify(S)),view:null});switchProject('api96a')"); pg.wait_for_timeout(800)
    R("NBE.on=true;NBE.ready=true;window.APP1=PJ.cur;window.APQ=qsAdd();window.APA=as4Add();APQ.vol=0.55;APA.pan=0.2;"
      "APQ.clips=[{id:rid(),name:'q',start:0,len:4,notes:[{p:48,s:0,l:1,v:.8},{p:60,s:2,l:2,v:.9}]}];APA.clips=[{id:rid(),name:'a',start:4,len:4,notes:[{p:36,s:0,l:4,v:.85}]}];changed(false);"
      "window.W={q:%s(APQ),a:%s(APA)};window.IDS={q:APQ.id,a:APA.id,qc:APQ.clips[0].id,ac:APA.clips[0].id};window.CB={}" % (STRIP, STRIP))
    for k, nm in (('q', 'APQ'), ('a', 'APA')):
        R("SELCS.clear();selC=null;selT=%s.id;focusArea='arr';clipCopy(null,false);CB.%s=CLIPB" % (nm, k))
        ok(J("!!CB.%s&&CB.%s.kind==='track'" % (k, k)), nm + ': Copy with no clip selected takes the whole track', J("CB.%s&&CB.%s.kind" % (k, k)))
    R("""const s2=JSON.parse(JSON.stringify(S));s2.tracks=s2.tracks.filter(t=>t.name==='Pad').map(t=>Object.assign(t,{id:rid(),name:'Other'}));s2.pauto={};
      PJ.list.push({id:'api96',name:'api96',S:s2,view:null});switchProject('api96')"""); pg.wait_for_timeout(800)
    R("NBE.on=true;NBE.ready=true")
    ok(J("PJ.cur") == 'api96' and J("S.tracks.length") == 1, 'song 2 is open with one track', J("S.tracks.map(t=>t.name)"))
    for k, nm in (('q', 'Quasar'), ('a', 'Proxima Centauri')):
        R("SELCS.clear();selC=null;selT=S.tracks[S.tracks.length-1].id;CLIPB=CB.%s;clipPaste(null)" % k); pg.wait_for_timeout(300)
        t = "S.tracks.find(t=>t.id===selT)"
        ok(J("(()=>{const t=%s;return !!t&&%s(t)===W.%s&&t.id!==IDS.%s&&t.clips[0].id!==IDS.%sc})()" % (t, STRIP, k, k, k)), nm + ': pasted in song 2 with every value, its clip, fresh ids', J("%s&&%s.name" % (t, t)))
        n = J("(()=>{const t=%s,n=nbScene(false).scene.nodes.find(n=>n.id===String(t.id));return n&&[!!n.inst,(n.clips||[]).map(c=>c.notes.map(x=>x.p))]})()" % t)
        ok(n and n[0] and n[1] == J("[%s.clips[0].notes.map(x=>x.p)]" % t), nm + ": song 2's scene node has the instrument and the notes", n)
    R("switchProject(APP1)"); pg.wait_for_timeout(800)
    ok(J("(()=>{const q=S.tracks.find(t=>t.id===IDS.q),a=S.tracks.find(t=>t.id===IDS.a);return !!q&&!!a&&%s(q)===W.q&&%s(a)===W.a})()" % (STRIP, STRIP)), 'song 1 is unchanged', '')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
