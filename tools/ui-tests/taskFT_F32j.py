#!/usr/bin/env python3
"""Task FT-F32j (lane I2): the Clip launcher's scenes and clip slots in DAWproject export and import. The export writes Scenes with one
   ClipSlot per launcher track (empty slots have a stop button), slot clips loop over their length, follow actions and quantise go into
   fortuan/scenes.json; the import rebuilds S.ses on the new tracks; without the extras the scenes and clips still come back; the open
   song is untouched; the opened project saves to .421 and reopens with its launcher.
   python3 tools/ui-tests/taskFT_F32j.py [index.html] [out dir]"""
import sys, os, json, base64, io, zipfile
from lxml import etree
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task FT-F32j
OUTD = sys.argv[2] if len(sys.argv) > 2 else '.'
XSD = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'feature-lab', 'ft2', 'dawproject')
SONG = r"""(()=>{ensureCtx();const v=mkTrack('inst','venom','Lead','#4c8dff');v.clips.push(mkClip({start:0,len:8,name:'arr',notes:[{p:60,s:0,l:1,v:.8}]}));
  const k=mkTrack('inst','keys','Keys','#ff8c4c');const e=mkTrack('inst','keys','Empty','#888888');S.tracks=[v,k,e];S.bpm=140;
  const a=mkClip({start:0,len:4,off:2,name:'A1',notes:[{p:62,s:2,l:1,v:.7},{p:65,s:3,l:.5,v:.6}]}),b=mkClip({start:0,len:8,name:'B1',notes:[{p:67,s:0,l:2,v:.9}]});
  a.fa={a:'next',n:2};const c=mkClip({start:0,len:2,name:'K1',notes:[{p:48,s:0,l:1,v:.5}]});
  S.ses={v:1,q:2,sc:[{id:'s1',n:'Intro'},{id:'s2',n:'Drop'}],sl:{[v.id]:{s1:a,s2:b},[k.id]:{s2:c}}};
  changed(true);return [v.id,k.id]})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139}); pg.wait_for_timeout(500)
    ok(R("typeof FT_HOOKS.dawproject.scenes.read==='function'&&FT32.scenes===ftF32jScenes&&FT32B.scenes===ftF32jImport"), 'hooks exist')
    ids = R(SONG); ok(bool(ids), 'test song: 2 scenes, 3 slot clips, a follow action, quantise 2 bars')
    before = R("JSON.stringify({t:S.tracks,s:S.ses},(k,v)=>k[0]==='_'?undefined:v)")
    R("""(()=>{window.__z=null;FT_HOOKS.dawproject.build().then(B=>{window.__rep=B.report;window.__rl=FT_HOOKS.dawproject.report(B.report);return FT_HOOKS.dawproject.pack(B)}).then(x=>{window.__blob=x;return x.arrayBuffer()}).then(a=>{const u=new Uint8Array(a);let s='';
      for(let i=0;i<u.length;i+=32768)s+=String.fromCharCode.apply(null,u.subarray(i,i+32768));window.__z=btoa(s)}).catch(e=>{window.__z='ERR '+e.message});return 1})()""")
    pg.wait_for_function("()=>window.__z", timeout=60000)
    z = R("window.__z"); ok(not z.startswith('ERR'), 'export built', z[:200])
    Z = zipfile.ZipFile(io.BytesIO(base64.b64decode(z)))
    sch = etree.XMLSchema(etree.parse(os.path.join(XSD, 'Project.xsd')))
    doc = etree.fromstring(Z.read('project.xml')); v = sch.validate(doc)
    ok(v, 'project.xml validates against Project.xsd with Scenes', '' if v else str(sch.error_log)[:600])
    sc = doc.findall('./Scenes/Scene')
    ok([s.get('name') for s in sc] == ['Intro', 'Drop'], 'two Scene elements with their names', [s.get('name') for s in sc])
    slots = [s.findall('./Lanes/ClipSlot') for s in sc]
    ok([len(x) for x in slots] == [2, 2], 'one ClipSlot per launcher track with clips (the empty track is left out)', [len(x) for x in slots])
    ok(slots[0][1].get('hasStop') == 'true' and slots[0][1].find('Clip') is None and slots[1][1].find('Clip') is not None, 'an empty slot has a stop button, a full one has its clip')
    a1 = slots[0][0].find('Clip')
    ok(a1 is not None and a1.get('time') == '0' and a1.get('duration') == '4' and a1.get('playStart') == '2' and a1.get('loopStart') == '2' and a1.get('loopEnd') == '6' and len(a1.findall('./Notes/Note')) == 2,
       'slot clip A1: time 0, length 4, plays and loops from beat 2, two notes', dict(a1.attrib) if a1 is not None else None)
    arr = doc.findall('.//Arrangement//Clip'); ok(len(arr) == 1 and arr[0].get('name') == 'arr', 'the arrangement still has only its own clip', len(arr))
    J = json.loads(Z.read('fortuan/scenes.json'))
    ok(J.get('q') == 2 and list(J['sc'][0]['fa'].values()) == [{'a': 'next', 'n': 2}], 'scenes.json keeps the quantise and the follow action', J)
    rep = R("window.__rep"); rl = ' '.join(R("window.__rl"))
    ok(rep.get('scenes') == 2 and rep.get('slots') == 3 and rep.get('clips') == 1, 'report counts: 2 scenes, 3 slot clips, 1 arrangement clip', [rep.get('scenes'), rep.get('slots'), rep.get('clips')])
    ok('Clip launcher: 2 scenes with 3 clips go across' in rl, 'the report says so in words', rl[-300:])
    aft = R("JSON.stringify({t:S.tracks,s:S.ses},(k,v)=>k[0]==='_'?undefined:v)")
    ok(aft == before, 'exporting leaves the open song alone')
    rt = R("""(async()=>{const r=await FT_HOOKS.dawproject.read(new File([__blob],'I.dawproject'));const X=r.S,id=n=>X.tracks.find(t=>t.name===n),V=id('Lead'),K=id('Keys'),s=X.ses;
      const sl=s&&s.sl[V.id]||{},a=sl[s.sc[0].id],b2=sl[s.sc[1].id],c=s&&(s.sl[K.id]||{})[s.sc[1].id];
      return{n:s?s.sc.map(x=>x.n):null,q:s&&s.q,a:a?[a.start,a.len,a.off,a.notes.map(n=>[n.p,n.s]),a.fa]:null,b:b2?[b2.len,b2.notes.length]:null,c:c?[c.len,c.notes[0].p]:null,
        arr:V.clips.map(c=>c.name),kc:K.clips.length,keys:Object.keys(s.sl).length,rep:FT_HOOKS.dawproject.importReport(r.report)}})()""")
    ok(rt['n'] == ['Intro', 'Drop'] and rt['q'] == 2, 'import: both scenes with names and the quantise', rt)
    ok(rt['a'] == [0, 4, 2, [[62, 2], [65, 3]], {'a': 'next', 'n': 2}] and rt['b'] == [8, 1] and rt['c'] == [2, 48], 'import: slot clips on the new tracks with offset, notes and follow action', rt)
    ok(rt['arr'] == ['arr'] and rt['kc'] == 0 and rt['keys'] == 2, 'import: slot clips stay out of the arrangement', rt)
    ok('Clip launcher: 2 scenes with 3 clips' in ' '.join(rt['rep']), 'import report names the launcher', rt['rep'])
    zb = io.BytesIO(); Zo = zipfile.ZipFile(zb, 'w', zipfile.ZIP_DEFLATED)
    for n in Z.namelist():
        if not n.startswith('fortuan/'): Zo.writestr(n, Z.read(n))
    Zo.close()
    pg.evaluate("a=>{window.__a=a}", base64.b64encode(zb.getvalue()).decode())
    fo = R("""(async b64=>{const s=atob(b64),u=new Uint8Array(s.length);for(let i=0;i<s.length;i++)u[i]=s.charCodeAt(i);
      const r=await FT_HOOKS.dawproject.read(new File([u],'O.dawproject'));const X=r.S.ses;return X?[X.sc.length,X.q==null,Object.values(X.sl).reduce((n,o)=>n+Object.keys(o).length,0),Object.values(X.sl).some(o=>Object.values(o).some(c=>c.fa))]:null})(window.__a)""")
    ok(fo == [2, True, 3, False], 'without the extras (another app): scenes and clips come back, no follow actions, default quantise', fo)
    R("(async()=>{window.__op=await FT_HOOKS.dawproject.import(new File([__blob],'I.dawproject'))})();1")
    pg.wait_for_function("()=>window.__op!==undefined", timeout=30000); pg.wait_for_timeout(1200)
    pf = R("""(async()=>{const{blob}=await pfPack(curP());const K=(await unpackProject(new File([blob],'z.421'))).project;const s=K.ses;
      return{op:window.__op===true,sc:s?s.sc.map(x=>x.n):null,n:s?Object.values(s.sl).reduce((n,o)=>n+Object.keys(o).length,0):0}})()""")
    ok(pf['op'] and pf['sc'] == ['Intro', 'Drop'] and pf['n'] == 3, 'the opened project saves to .421 and reopens with its launcher', pf)
    R("FT_HOOKS.clipSlots.open&&FT_HOOKS.clipSlots.open();1"); pg.wait_for_timeout(800)
    pg.screenshot(path=os.path.join(OUTD, 'ftF32j_dark.png'))
    errs = [l for l in logs if 'F32' in str(l) or 'DAWproject' in str(l) or 'scene' in str(l).lower()]
    ok(not errs, 'no errors logged', errs)
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
