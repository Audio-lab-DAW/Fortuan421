#!/usr/bin/env python3
"""Task FT-F32f (lane I2): curved automation in DAWproject export and import. Curved segments are written as short straight pieces
   (within 0.2% of the curve), step shapes as 'hold' points; fortuan/curves.json brings the lanes back in Fortuan exactly; a file from
   another app (no curves.json) reads 'hold' points as steps; the opened project saves to .421 and reopens; the open song is untouched.
   python3 tools/ui-tests/taskFT_F32f.py [index.html] [out dir]"""
import sys, os, json, base64, io, zipfile
from lxml import etree
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task FT-F32f
OUTD = sys.argv[2] if len(sys.argv) > 2 else '.'
XSD = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'feature-lab', 'ft2', 'dawproject')
SONG = r"""(()=>{ensureCtx();const t=mkTrack('inst','keys','Curvy','#4c8dff');t.clips.push(mkClip({start:0,len:16,name:'k',notes:[0,4,8,12].map(s=>({p:60,s,l:3,v:.8}))}));
  const u=mkTrack('inst','keys','Plain','#ff8c4c');u.clips.push(mkClip({start:0,len:4,name:'p',notes:[{p:64,s:0,l:2,v:.8}]}));S.tracks=[t,u];S.bpm=128;
  S.pauto={['t:'+t.id+':vol']:[{b:0,v:.2,c:.5},{b:4,v:.9,c:-1},{b:8,v:.3,c:5},{b:10,v:.7,c:-5},{b:12,v:.4},{b:14,v:.8}],['t:'+u.id+':pan']:[{b:0,v:.2},{b:4,v:.8}]};
  changed(true);window.__T=n=>S.tracks.find(t=>t.name===n);return true})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139}); pg.wait_for_timeout(500)
    ok(R("typeof FT_HOOKS.dawproject.curves.points==='function'&&typeof FT32.pts==='function'"), 'hooks exist')
    ok(R(SONG), 'test song with curved, step and straight lanes made')
    pg.wait_for_timeout(800)
    before = R("JSON.stringify({t:S.tracks,a:S.pauto},(k,v)=>k[0]==='_'?undefined:v)")
    R("""(()=>{window.__z=null;FT_HOOKS.dawproject.build().then(B=>{window.__rep=B.report;window.__rl=FT_HOOKS.dawproject.report(B.report);return FT_HOOKS.dawproject.pack(B)}).then(x=>{window.__blob=x;return x.arrayBuffer()}).then(a=>{const u=new Uint8Array(a);let s='';
      for(let i=0;i<u.length;i+=32768)s+=String.fromCharCode.apply(null,u.subarray(i,i+32768));window.__z=btoa(s)}).catch(e=>{window.__z='ERR '+e.message});return 1})()""")
    pg.wait_for_function("()=>window.__z", timeout=60000)
    z = R("window.__z"); ok(not z.startswith('ERR'), 'export built', z[:200])
    raw = base64.b64decode(z); Z = zipfile.ZipFile(io.BytesIO(raw))
    sch = etree.XMLSchema(etree.parse(os.path.join(XSD, 'Project.xsd')))
    doc = etree.fromstring(Z.read('project.xml')); v = sch.validate(doc)
    ok(v, 'project.xml validates against Project.xsd', '' if v else str(sch.error_log)[:600])
    ok('fortuan/curves.json' in Z.namelist(), 'fortuan/curves.json is in the file', Z.namelist())
    J = json.loads(Z.read('fortuan/curves.json'))
    ok(len(J['lanes']) == 1, 'curves.json holds only the curved lane', list(J['lanes']))
    tr = {t.get('name'): t for t in doc.iter('Track')}
    def lane(n, par='Volume'):
        vid = tr[n].find('Channel').find(par).get('id')
        for pts in doc.iter('Points'):
            if pts.find('Target').get('parameter') == vid: return [(float(q.get('time')), float(q.get('value')), q.get('interpolation')) for q in pts.iter('RealPoint')]
        return None
    def at(L, bb):
        if bb <= L[0][0]: return L[0][1]
        for (b0, v0, i0), (b1, v1, _) in zip(L, L[1:]):
            if b0 <= bb < b1: return v0 if i0 == 'hold' else v0 + (v1 - v0) * (bb - b0) / (b1 - b0)
        return L[-1][1]
    lc = lane('Curvy')
    ok(lc and len(lc) > 12 and all(q[2] == 'linear' for q in lc), 'the curved lane is written as many straight pieces', lc and len(lc))
    bs = [i / 16 for i in range(0, 16 * 15)]
    ex = [at(lc, x) for x in bs]
    pg.evaluate("a=>{window.__a=a}", {'b': bs, 'v': ex})
    d = R("(a=>{const P=S.pauto['t:'+__T('Curvy').id+':vol'];let m=0,w=-1;a.b.forEach((x,i)=>{const e=Math.abs(SPEC_VOL.n(a.v[i])-envAt(P,x,.5));if(e>m){m=e;w=x}});return[m,w]})(window.__a)")
    ok(d[0] < .003, 'other apps hear the same move: the written lane stays within 0.3% of the curve, step shapes too', d)
    lp = lane('Plain', 'Pan')
    ok(lp and len(lp) == 2 and all(q[2] == 'linear' for q in lp), 'a straight lane is written as before (two linear points)', lp)
    rep = R("window.__rep"); rl = ' '.join(R("window.__rl"))
    ok(rep['curvesBaked'] == 5 and not rep.get('curves') and 'opens them as drawn' in rl, 'the report says the 5 volume segments were written as pieces', [rep.get('curvesBaked'), rl])
    aft = R("JSON.stringify({t:S.tracks,a:S.pauto},(k,v)=>k[0]==='_'?undefined:v)"); ok(aft == before, 'exporting leaves the open song alone')
    rt = R("""(async()=>{const r=await FT_HOOKS.dawproject.read(new File([__blob],'C.dawproject'));const X=r.S,id=n=>X.tracks.find(t=>t.name===n);
      const a=X.pauto['t:'+id('Curvy').id+':vol'],o=S.pauto['t:'+__T('Curvy').id+':vol'];
      return{same:JSON.stringify(a)===JSON.stringify(o),a,pan:(X.pauto['t:'+id('Plain').id+':pan']||[]).length,rep:FT_HOOKS.dawproject.importReport(r.report)}})()""")
    ok(rt['same'], 'import: the curved lane comes back with the same points and shapes', rt['a'])
    ok(rt['pan'] == 2 and 'came back as drawn' in ' '.join(rt['rep']), 'import: the straight lane comes back, the report names the curves', rt['rep'])
    # a file from another app: the same project.xml without fortuan/curves.json
    zb = io.BytesIO(); Zo = zipfile.ZipFile(zb, 'w', zipfile.ZIP_DEFLATED)
    lp[0]  # the Plain pan lane: its first point becomes a 'hold' point, as other apps write steps
    vid = tr['Plain'].find('Channel').find('Pan').get('id')
    for pts in doc.iter('Points'):
        if pts.find('Target').get('parameter') == vid: next(pts.iter('RealPoint')).set('interpolation', 'hold')
    for n in Z.namelist():
        if n == 'project.xml': Zo.writestr(n, etree.tostring(doc, xml_declaration=True, encoding='UTF-8', standalone=True))
        elif n != 'fortuan/curves.json': Zo.writestr(n, Z.read(n))
    Zo.close()
    pg.evaluate("a=>{window.__a=a}", base64.b64encode(zb.getvalue()).decode())
    fo = R("""(async b64=>{const s=atob(b64),u=new Uint8Array(s.length);for(let i=0;i<s.length;i++)u[i]=s.charCodeAt(i);
      const r=await FT_HOOKS.dawproject.read(new File([u],'O.dawproject'));const X=r.S,t=X.tracks.find(t=>t.name==='Curvy'),P=X.pauto['t:'+t.id+':vol'];
      const o=S.pauto['t:'+__T('Curvy').id+':vol'];const pp=X.pauto['t:'+X.tracks.find(t=>t.name==='Plain').id+':pan'];let m=0;for(let x=0;x<15;x+=1/16){m=Math.max(m,Math.abs(envAt(P,x,.5)-envAt(o,x,.5)))}
      return{n:P.length,steps:pp.filter(q=>q.c===5).length,pp,m,rep:FT_HOOKS.dawproject.importReport(r.report)}})(window.__a)""")
    ok(fo['steps'] == 1 and fo['m'] < .003, 'without curves.json (another app): the baked lane plays the same move, a hold point reads as a step', fo)
    ok('read as steps' in ' '.join(fo['rep']), 'the import report names the step points', fo['rep'])
    R("(async()=>{window.__op=await FT_HOOKS.dawproject.import(new File([__blob],'C.dawproject'))})();1")
    pg.wait_for_function("()=>window.__op!==undefined", timeout=30000); pg.wait_for_timeout(1200)
    pf = R("""(async()=>{const{blob}=await pfPack(curP());const K=(await unpackProject(new File([blob],'z.421'))).project;const t=K.tracks.find(t=>t.name==='Curvy');const P=K.pauto['t:'+t.id+':vol'];
      return{op:window.__op===true,n:P.length,c:P.map(q=>q.c||0)}})()""")
    ok(pf['op'] and pf['n'] == 6 and pf['c'] == [.5, -1, 5, -5, 0, 0], 'the opened project saves to .421 and reopens with its curves', pf)
    pg.screenshot(path=os.path.join(OUTD, 'ftF32f_dark.png'))
    errs = [l for l in logs if 'F32' in str(l) or 'DAWproject' in str(l) or 'curves' in str(l)]
    ok(not errs, 'no errors logged', errs)
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
