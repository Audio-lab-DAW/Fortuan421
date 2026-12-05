#!/usr/bin/env python3
"""Task FT-F32g (lane I2): send automation and instrument knob automation in DAWproject export and import. Send lanes target the
   Send's Volume (also a send that is only automated), instrument lanes (Venom 'i:', controls 'c:') go into fortuan/lanes.json and come
   back exactly; a file from another app reads send lanes too; macro lanes stay left out; the opened project saves to .421 and reopens.
   python3 tools/ui-tests/taskFT_F32g.py [index.html] [out dir]"""
import sys, os, json, base64, io, zipfile
from lxml import etree
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task FT-F32g
OUTD = sys.argv[2] if len(sys.argv) > 2 else '.'
XSD = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'feature-lab', 'ft2', 'dawproject')
SONG = r"""(()=>{ensureCtx();const v=mkTrack('inst','venom','Lead','#4c8dff');v.clips.push(mkClip({start:0,len:16,name:'l',notes:[0,4,8,12].map(s=>({p:60,s,l:3,v:.8}))}));
  const k=mkTrack('inst','keys','Keys','#ff8c4c');k.clips.push(mkClip({start:0,len:4,name:'k',notes:[{p:64,s:0,l:2,v:.8}]}));
  const r=mkTrack('audio',null,'Verb','#3ecf8e');r.kind='return';S.tracks=[v,k,r];S.bpm=128;v.sends={[r.id]:.5};k.sends={};
  const vk=Object.keys(VNP).find(x=>typeof v.inst[x]==='number');window.__vk=vk;
  S.pauto={['t:'+v.id+':sd-'+r.id]:[{b:0,v:.3},{b:4,v:.9,c:.5},{b:8,v:.5}],['t:'+k.id+':sd-'+r.id]:[{b:0,v:0},{b:8,v:.8}],
    ['i:'+v.id+':'+vk]:[{b:0,v:.1},{b:6,v:.7,c:-1},{b:12,v:.4}],['c:'+k.id+':cut']:[{b:0,v:.2},{b:8,v:.6}],['x:'+k.id+':m1']:[{b:0,v:.2},{b:8,v:.6}]};
  changed(true);window.__T=n=>S.tracks.find(t=>t.name===n);return vk})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139}); pg.wait_for_timeout(500)
    ok(R("typeof FT_HOOKS.dawproject.lanes.read==='function'&&typeof FT32.sends==='function'"), 'hooks exist')
    vk = R(SONG); ok(bool(vk), 'test song with send lanes, a Venom knob lane, a control lane and a macro lane made', vk)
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
    tr = {t.get('name'): t for t in doc.iter('Track')}
    def sendvol(n):
        s = tr[n].find('Channel').find('Sends')
        return s is not None and s.find('Send').find('Volume')
    def lane(pid):
        for pts in doc.iter('Points'):
            if pts.find('Target').get('parameter') == pid: return [(float(q.get('time')), float(q.get('value'))) for q in pts.iter('RealPoint')]
    sl, sk = sendvol('Lead'), sendvol('Keys')
    ok(sl is not None and abs(float(sl.get('value')) - .5) < 1e-9, 'the Lead send is written at its level')
    ok(sk is not None and float(sk.get('value')) == 0, 'the Keys send, only automated, is written at level 0')
    ll, lk = lane(sl.get('id')), lane(sk.get('id'))
    ok(ll and len(ll) > 3 and lk and len(lk) >= 2, 'both send lanes point at their Send Volume', [ll and len(ll), lk and len(lk)])
    names = Z.namelist(); ok('fortuan/lanes.json' in names, 'fortuan/lanes.json is in the file', names)
    J = json.loads(Z.read('fortuan/lanes.json')); ks = sorted(x['k'] for x in J['lanes'])
    ok(ks == ['c', 'i'], 'lanes.json holds the Venom knob lane and the control lane, not the macro', ks)
    rep = R("window.__rep"); rl = ' '.join(R("window.__rl"))
    ok(rep.get('sendLanes') == 2 and rep.get('instLanes') == 2 and rep['autoSkip'] == {'x': 1}, 'report counts: 2 send lanes, 2 instrument lanes, 1 macro lane left out', [rep.get('sendLanes'), rep.get('instLanes'), rep['autoSkip']])
    ok('came across on their sends' in rl and 'kept for Fortuan 4:2:1 only' in rl and '1 macro automation lane was left out' in rl and 'or a send' not in rl, 'the report says so in words', rl)
    aft = R("JSON.stringify({t:S.tracks,a:S.pauto},(k,v)=>k[0]==='_'?undefined:v)"); ok(aft == before, 'exporting leaves the open song alone')
    rt = R("""(async()=>{const r=await FT_HOOKS.dawproject.read(new File([__blob],'G.dawproject'));const X=r.S,id=n=>X.tracks.find(t=>t.name===n),o=n=>__T(n);
      const eq=(a,b)=>JSON.stringify(X.pauto[a])===JSON.stringify(S.pauto[b]);const V=id('Verb');
      return{sl:eq('t:'+id('Lead').id+':sd-'+V.id,'t:'+o('Lead').id+':sd-'+o('Verb').id),sk:eq('t:'+id('Keys').id+':sd-'+V.id,'t:'+o('Keys').id+':sd-'+o('Verb').id),
        i:eq('i:'+id('Lead').id+':'+__vk,'i:'+o('Lead').id+':'+__vk),c:eq('c:'+id('Keys').id+':cut','c:'+o('Keys').id+':cut'),x:!!X.pauto['x:'+id('Keys').id+':m1'],
        lv:(id('Lead').sends||{})[V.id],rep:FT_HOOKS.dawproject.importReport(r.report)}})()""")
    ok(rt['sl'] and rt['sk'], 'import: both send lanes come back exactly', rt)
    ok(rt['i'] and rt['c'] and not rt['x'], 'import: the Venom and control lanes come back exactly, the macro lane does not', rt)
    ok(rt['lv'] == .5 and 'instrument knob lanes came back' in ' '.join(rt['rep']), 'import: send level kept, report names the lanes', rt['rep'])
    # another app's file: the same project.xml without the fortuan/ extras
    zb = io.BytesIO(); Zo = zipfile.ZipFile(zb, 'w', zipfile.ZIP_DEFLATED)
    for n in names:
        if not n.startswith('fortuan/'): Zo.writestr(n, Z.read(n))
    Zo.close()
    pg.evaluate("a=>{window.__a=a}", base64.b64encode(zb.getvalue()).decode())
    fo = R("""(async b64=>{const s=atob(b64),u=new Uint8Array(s.length);for(let i=0;i<s.length;i++)u[i]=s.charCodeAt(i);
      const r=await FT_HOOKS.dawproject.read(new File([u],'O.dawproject'));const X=r.S,id=n=>X.tracks.find(t=>t.name===n),V=id('Verb');
      const P=X.pauto['t:'+id('Lead').id+':sd-'+V.id],o=S.pauto['t:'+__T('Lead').id+':sd-'+__T('Verb').id];let m=0,w=0;for(let x=0;x<10;x+=1/64){const e=Math.abs(envAt(P,x,.5)-envAt(o,x,.5));if(e>m){m=e;w=x}}
      return{n:P?P.length:0,m,w,i:!!X.pauto['i:'+id('Lead').id+':'+__vk]}})(window.__a)""")
    ok(fo['n'] > 3 and fo['m'] < .005 and not fo['i'], 'without the extras (another app): the send lane reads back within 0.5% of the move (Fortuan draws between the pieces on its own scale), no instrument lanes', fo)
    R("(async()=>{window.__op=await FT_HOOKS.dawproject.import(new File([__blob],'G.dawproject'))})();1")
    pg.wait_for_function("()=>window.__op!==undefined", timeout=30000); pg.wait_for_timeout(1200)
    pf = R("""(async()=>{const{blob}=await pfPack(curP());const K=(await unpackProject(new File([blob],'z.421'))).project;const id=n=>K.tracks.find(t=>t.name===n);
      return{op:window.__op===true,s:(K.pauto['t:'+id('Keys').id+':sd-'+id('Verb').id]||[]).length,i:(K.pauto['i:'+id('Lead').id+':'+__vk]||[]).map(q=>q.c||0)}})()""")
    ok(pf['op'] and pf['s'] == 2 and pf['i'] == [0, -1, 0], 'the opened project saves to .421 and reopens with its send and knob lanes', pf)
    pg.screenshot(path=os.path.join(OUTD, 'ftF32g_dark.png'))
    errs = [l for l in logs if 'F32' in str(l) or 'DAWproject' in str(l) or 'lanes' in str(l)]
    ok(not errs, 'no errors logged', errs)
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
