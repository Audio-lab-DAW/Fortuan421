#!/usr/bin/env python3
"""Task FT-F32h (lane I2): track macro panels and macro lanes in DAWproject export and import. A control moved only by a macro lane gets
   that move as its own lane for other apps; fortuan/macros.json brings the panel, its links and lanes back in Fortuan and the lanes written
   for other apps go; VCAs still fold; the opened project saves to .421 and reopens with its macros.
   python3 tools/ui-tests/taskFT_F32h.py [index.html] [out dir]"""
import sys, os, json, base64, io, zipfile
from lxml import etree
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task FT-F32h
OUTD = sys.argv[2] if len(sys.argv) > 2 else '.'
XSD = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'feature-lab', 'ft2', 'dawproject')
SONG = r"""(()=>{ensureCtx();const v=mkTrack('inst','venom','Lead','#4c8dff');v.clips.push(mkClip({start:0,len:16,name:'l',notes:[0,4,8,12].map(s=>({p:60,s,l:3,v:.8}))}));
  const k=mkTrack('inst','keys','Keys','#ff8c4c');k.clips.push(mkClip({start:0,len:4,name:'k',notes:[{p:64,s:0,l:2,v:.8}]}));
  const c=mkFx('comp');k.fx.push(c);S.tracks=[v,k];S.bpm=128;const vk=Object.keys(VNP).find(x=>typeof v.inst[x]==='number');window.__vk=vk;
  S.vca=[{id:'va',n:'VCA 1',db:-3,mute:false}];v.vca='va';
  k.macro={items:[{id:'km1',kind:'dial',x:0,y:0,w:2,h:2,name:'Drive',col:'#3ecf8e',v:.2,routes:[
      {pid:'f:'+k.id+':'+c.id+':threshold',a:.1,b:.9,inv:false,ax:'x'},{pid:'t:'+k.id+':vol',a:0,b:1,inv:true,ax:'x'},
      {pid:'i:'+v.id+':'+vk,a:.2,b:.6,inv:false,ax:'x'},{pid:'f:nope:nope:q',a:0,b:1,inv:false,ax:'x'}]},
    {id:'kl1',kind:'label',x:2,y:0,w:2,h:1,name:'Tone',col:'#ff8c4c',v:0,routes:[]}]};
  S.pauto={['x:'+k.id+':km1']:[{b:0,v:.2},{b:4,v:.8,c:.6},{b:8,v:.5}],['t:'+k.id+':vol']:[{b:0,v:.7},{b:8,v:.4}]};
  changed(true);window.__T=n=>S.tracks.find(t=>t.name===n);window.__c=c.id;return vk})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139}); pg.wait_for_timeout(500)
    ok(R("typeof FT_HOOKS.dawproject.macros.read==='function'&&typeof ftF32hFold==='function'"), 'hooks exist')
    vk = R(SONG); ok(bool(vk), 'test song with a macro panel, a macro lane, a VCA', vk)
    pg.wait_for_timeout(800)
    before = R("JSON.stringify({t:S.tracks,a:S.pauto},(k,v)=>k[0]==='_'?undefined:v)")
    R("""(()=>{window.__z=null;FT_HOOKS.dawproject.build().then(B=>{window.__rep=B.report;window.__rl=FT_HOOKS.dawproject.report(B.report);return FT_HOOKS.dawproject.pack(B)}).then(x=>{window.__blob=x;return x.arrayBuffer()}).then(a=>{const u=new Uint8Array(a);let s='';
      for(let i=0;i<u.length;i+=32768)s+=String.fromCharCode.apply(null,u.subarray(i,i+32768));window.__z=btoa(s)}).catch(e=>{window.__z='ERR '+e.message});return 1})()""")
    pg.wait_for_function("()=>window.__z", timeout=60000)
    z = R("window.__z"); ok(not z.startswith('ERR'), 'export built', z[:200])
    Z = zipfile.ZipFile(io.BytesIO(base64.b64decode(z)))
    sch = etree.XMLSchema(etree.parse(os.path.join(XSD, 'Project.xsd')))
    doc = etree.fromstring(Z.read('project.xml')); v = sch.validate(doc)
    ok(v, 'project.xml validates against Project.xsd', '' if v else str(sch.error_log)[:600])
    thr = [e for e in doc.iter('RealParameter') if e.get('name') == 'threshold']
    def lane(pid):
        for pts in doc.iter('Points'):
            if pts.find('Target').get('parameter') == pid: return [(float(q.get('time')), float(q.get('value'))) for q in pts.iter('RealPoint')]
    Ls = [lane(e.get('id')) for e in thr]; Ls = [x for x in Ls if x]
    ok(len(thr) >= 1 and len(Ls) == 1, 'the Compressor threshold parameter is in the file with one lane', len(thr))
    L = Ls[0] if Ls else None
    e0, e4 = R("[specD(FXDEF.comp.p.threshold).v(.1+.8*.2),specD(FXDEF.comp.p.threshold).v(.1+.8*.8)]")
    ok(L and abs(L[0][1] - e0) < 1e-6 and any(abs(t - 4) < 1e-9 and abs(y - e4) < 1e-6 for t, y in L) and len(L) > 3,
       'other apps: the threshold gets the macro move in its range (curve written as pieces)', [L and L[:3], e0, e4])
    names = Z.namelist(); ok('fortuan/macros.json' in names and 'fortuan/vca.json' in names, 'fortuan/macros.json and fortuan/vca.json are in the file', names)
    J = json.loads(Z.read('fortuan/macros.json'))
    ok(len(J['macros']) == 1 and len(J['macros'][0]['items']) == 2 and len(J['baked']) == 1 and len(J['macros'][0]['items'][0]['routes']) == 3,
       'macros.json: one panel, two controls, three links kept, one lane written for other apps', J['baked'])
    rep = R("window.__rep"); rl = ' '.join(R("window.__rl"))
    ok(rep.get('macros') == 1 and rep.get('macroLanes') == 1 and rep.get('macroFold') == 1 and rep.get('macroLost') == 1 and not rep['autoSkip'],
       'report counts: 1 macro control, 1 lane, 1 folded, 1 lost, nothing left out', [rep.get('macros'), rep.get('macroLanes'), rep.get('macroFold'), rep.get('macroLost'), rep['autoSkip']])
    ok('1 macro control and 1 macro automation lane are kept' in rl and 'gets that move as its own lane, so other apps play it' in rl and 'was left out' in rl and 'VCA' in rl, 'the report says so in words', rl[-280:])
    aft = R("JSON.stringify({t:S.tracks,a:S.pauto},(k,v)=>k[0]==='_'?undefined:v)"); ok(aft == before, 'exporting leaves the open song alone')
    rt = R("""(async()=>{const r=await FT_HOOKS.dawproject.read(new File([__blob],'H.dawproject'));const X=r.S,id=n=>X.tracks.find(t=>t.name===n),K=id('Keys'),V=id('Lead');
      const c=(K.fx||[]).find(f=>f.type==='comp'),M=K.macro,it=M&&M.items[0];
      return{n:M?M.items.length:0,name:it&&it.name,pids:it?it.routes.map(r=>r.pid):[],want:c?['f:'+K.id+':'+c.id+':threshold','t:'+K.id+':vol','i:'+V.id+':'+__vk]:[],inv:it&&it.routes[1].inv,
        x:JSON.stringify(X.pauto['x:'+K.id+':km1'])===JSON.stringify(S.pauto['x:'+__T('Keys').id+':km1']),thr:!!(c&&X.pauto['f:'+K.id+':'+c.id+':threshold']),
        vol:JSON.stringify(X.pauto['t:'+K.id+':vol'])===JSON.stringify(S.pauto['t:'+__T('Keys').id+':vol']),vca:(X.vca||[]).length===1&&V.vca==='va',rep:FT_HOOKS.dawproject.importReport(r.report)}})()""")
    ok(rt['n'] == 2 and rt['name'] == 'Drive' and rt['pids'] == rt['want'] and rt['inv'] is True, 'import: the panel comes back with its links on the new tracks and devices', rt)
    ok(rt['x'] and not rt['thr'] and rt['vol'] and rt['vca'], 'import: the macro lane comes back exactly, the lane written for other apps is gone, own lanes and the VCA stay', rt)
    ok('1 macro control came back with its links and 1 automation lane' in ' '.join(rt['rep']), 'import report names the macros', rt['rep'])
    # another app's file: without the fortuan/ extras the threshold keeps the move
    zb = io.BytesIO(); Zo = zipfile.ZipFile(zb, 'w', zipfile.ZIP_DEFLATED)
    for n in names:
        if not n.startswith('fortuan/'): Zo.writestr(n, Z.read(n))
    Zo.close()
    pg.evaluate("a=>{window.__a=a}", base64.b64encode(zb.getvalue()).decode())
    fo = R("""(async b64=>{const s=atob(b64),u=new Uint8Array(s.length);for(let i=0;i<s.length;i++)u[i]=s.charCodeAt(i);
      const r=await FT_HOOKS.dawproject.read(new File([u],'O.dawproject'));const K=r.S.tracks.find(t=>t.name==='Keys'),c=K.fx.find(f=>f.type==='comp');
      return{thr:(r.S.pauto['f:'+K.id+':'+c.id+':threshold']||[]).length,m:!!K.macro}})(window.__a)""")
    ok(fo['thr'] > 3 and not fo['m'], 'without the extras (another app): the threshold lane is there, no macro panel', fo)
    R("(async()=>{window.__op=await FT_HOOKS.dawproject.import(new File([__blob],'H.dawproject'))})();1")
    pg.wait_for_function("()=>window.__op!==undefined", timeout=30000); pg.wait_for_timeout(1200)
    pf = R("""(async()=>{const{blob}=await pfPack(curP());const K=(await unpackProject(new File([blob],'z.421'))).project;const k=K.tracks.find(t=>t.name==='Keys');
      return{op:window.__op===true,n:k.macro?k.macro.items.length:0,r:k.macro?k.macro.items[0].routes.length:0,x:(K.pauto['x:'+k.id+':km1']||[]).map(q=>q.c||0)}})()""")
    ok(pf['op'] and pf['n'] == 2 and pf['r'] == 3 and pf['x'] == [0, .6, 0], 'the opened project saves to .421 and reopens with its macro panel and lane', pf)
    pg.screenshot(path=os.path.join(OUTD, 'ftF32h_dark.png'))
    errs = [l for l in logs if 'F32' in str(l) or 'DAWproject' in str(l) or 'macro' in str(l)]
    ok(not errs, 'no errors logged', errs)
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
