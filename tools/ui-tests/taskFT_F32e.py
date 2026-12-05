#!/usr/bin/env python3
"""Task FT-F32e (lane I2): VCA faders in DAWproject export and import. Other apps get each member's real level (VCA folded into the channel
   volume, and a baked volume lane where the VCA or the member has automation); fortuan/vca.json brings the VCAs, their lane, members and
   the members' own faders and lanes back in Fortuan exactly; the opened project saves to .421 and reopens; the open song is untouched.
   python3 tools/ui-tests/taskFT_F32e.py [index.html] [out dir]"""
import sys, os, json, base64, io, zipfile, math
from lxml import etree
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task FT-F32e
OUTD = sys.argv[2] if len(sys.argv) > 2 else '.'
XSD = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'feature-lab', 'ft2', 'dawproject')
SONG = r"""(()=>{ensureCtx();const mk=n=>{const t=mkTrack('inst','keys',n,'#4c8dff');t.clips.push(mkClip({start:0,len:8,name:'k',notes:[0,2,4,6].map(s=>({p:60,s,l:1.8,v:.8}))}));t.vol=.5;return t};
  const a=mk('A'),c=mk('C'),d=mk('D'),e=mk('E');S.tracks=[a,c,d,e];S.bpm=140;S.pauto={['t:'+c.id+':vol']:[{b:0,v:SPEC_VOL.n(.5)},{b:8,v:SPEC_VOL.n(.25)}]};changed(true);
  const v1=FT_HOOKS.vca.create('Keys'),v2=FT_HOOKS.vca.create('Pad');FT_HOOKS.vca.add(v1.id,a.id);FT_HOOKS.vca.add(v1.id,c.id);FT_HOOKS.vca.add(v2.id,d.id);
  FT_HOOKS.vca.set(v1.id,{db:-6});FT_HOOKS.vca.set(v2.id,{db:-12});
  S.pauto['vca:'+v1.id]=[{b:0,v:dbN(0)},{b:3.99,v:dbN(0)},{b:4,v:dbN(-12)},{b:8,v:dbN(-12)}];changed(false);
  window.__T=n=>S.tracks.find(t=>t.name===n);window.__V=[v1.id,v2.id];return true})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139}); pg.wait_for_timeout(500)
    ok(R("typeof FT_HOOKS.dawproject.vca.fold==='function'&&typeof FT_HOOKS.vca.create==='function'"), 'hooks exist')
    ok(R(SONG), 'test song with two VCAs made')
    pg.wait_for_timeout(800)
    before = R("JSON.stringify({t:S.tracks,a:S.pauto,v:S.vca},(k,v)=>k[0]==='_'?undefined:v)")
    R("""(()=>{window.__z=null;FT_HOOKS.dawproject.build().then(B=>{window.__rep=B.report;window.__rl=FT_HOOKS.dawproject.report(B.report);return FT_HOOKS.dawproject.pack(B)}).then(x=>{window.__blob=x;return x.arrayBuffer()}).then(a=>{const u=new Uint8Array(a);let s='';
      for(let i=0;i<u.length;i+=32768)s+=String.fromCharCode.apply(null,u.subarray(i,i+32768));window.__z=btoa(s)}).catch(e=>{window.__z='ERR '+e.message});return 1})()""")
    pg.wait_for_function("()=>window.__z", timeout=60000)
    z = R("window.__z"); ok(not z.startswith('ERR'), 'export built', z[:200])
    Z = zipfile.ZipFile(io.BytesIO(base64.b64decode(z)))
    sch = etree.XMLSchema(etree.parse(os.path.join(XSD, 'Project.xsd')))
    doc = etree.fromstring(Z.read('project.xml')); v = sch.validate(doc)
    ok(v, 'project.xml still validates against Project.xsd', '' if v else str(sch.error_log)[:600])
    ok('fortuan/vca.json' in Z.namelist(), 'fortuan/vca.json is in the file', Z.namelist())
    J = json.loads(Z.read('fortuan/vca.json'))
    ok(len(J['vca']) == 2 and len(J['members']) == 3 and all(m['track'].startswith('id') for m in J['members']), 'vca.json: two VCAs, three members by Track id', J['members'])
    tr = {t.get('name'): t for t in doc.iter('Track')}
    vol = lambda n: float(tr[n].find('Channel').find('Volume').get('value'))
    ok(abs(vol('E') - .5) < 1e-9 and abs(vol('D') - .5 * 10 ** (-12 / 20)) < 1e-6 and abs(vol('A') - .5 * 10 ** (-6 / 20)) < 1e-6, 'channel volumes: VCA folded in, others untouched', [vol('A'), vol('D'), vol('E')])
    def lane(n):
        vid = tr[n].find('Channel').find('Volume').get('id')
        for pts in doc.iter('Points'):
            if pts.find('Target').get('parameter') == vid: return [(float(q.get('time')), float(q.get('value'))) for q in pts.iter('RealPoint')]
        return None
    def at(L, bb):
        for (b0, v0), (b1, v1) in zip(L, L[1:]):
            if b0 <= bb <= b1: return v0 + (v1 - v0) * (bb - b0) / (b1 - b0 or 1)
        return L[-1][1]
    la, lc = lane('A'), lane('C')
    db = lambda x: 20 * math.log10(x)
    ok(la and abs(db(at(la, 2)) - db(.5)) < .1 and abs(db(at(la, 6)) - db(.5 * 10 ** (-12 / 20))) < .1, 'A (no lane of its own) gets fader x VCA lane for other apps', la and [at(la, 2), at(la, 6)])
    ec = R("(()=>{const P=S.pauto['t:'+__T('C').id+':vol'];return SPEC_VOL.v(envAt(P,6,.5))*Math.pow(10,-12/20)})()")
    ok(lc and abs(db(at(lc, 6)) - db(ec)) < .25, 'C gets its own lane x VCA lane baked', lc and [at(lc, 6), ec])
    ok(lane('D') is None and lane('E') is None, 'D and E get no volume lane')
    rep = R("window.__rep"); rl = ' '.join(R("window.__rl"))
    ok(not rep['autoSkip'].get('vca') and 'VCA faders were folded' in rl, 'VCA lanes are not counted as left out; the report says they were folded', rl)
    aft = R("JSON.stringify({t:S.tracks,a:S.pauto,v:S.vca},(k,v)=>k[0]==='_'?undefined:v)"); ok(aft == before, 'exporting leaves the open song alone')
    rt = R("""(async()=>{const r=await FT_HOOKS.dawproject.read(new File([__blob],'V.dawproject'));const X=r.S,id=n=>X.tracks.find(t=>t.name===n),O=n=>S.tracks.find(t=>t.name===n);
      const lk=(Y,n)=>JSON.stringify(Y.pauto['t:'+(Y===X?id(n):O(n)).id+':vol']||null);
      return{vca:JSON.stringify(X.vca)===JSON.stringify(S.vca),lanes:__V.map(v=>JSON.stringify(X.pauto['vca:'+v]||null)===JSON.stringify(S.pauto['vca:'+v]||null)),
        mem:['A','C','D','E'].map(n=>(id(n).vca||null)===(O(n).vca||null)),vol:['A','C','D','E'].map(n=>id(n).vol),own:['A','C'].map(n=>lk(X,n)===lk(S,n)),
        rep:FT_HOOKS.dawproject.importReport(r.report)}})()""")
    ok(rt['vca'] and all(rt['lanes']), 'import: the VCAs and the VCA lane come back the same', rt)
    ok(all(rt['mem']) and all(abs(x - .5) < 1e-9 for x in rt['vol']) and all(rt['own']), 'import: members, their own faders and own lanes come back (no double VCA)', rt)
    ok('VCA faders came back' in ' '.join(rt['rep']), 'the import report names the VCAs', rt['rep'])
    R("(async()=>{window.__op=await FT_HOOKS.dawproject.import(new File([__blob],'V.dawproject'))})();1")
    pg.wait_for_function("()=>window.__op!==undefined", timeout=30000); pg.wait_for_timeout(1200)
    pf = R("""(async()=>{const{blob}=await pfPack(curP());const K=(await unpackProject(new File([blob],'z.421'))).project;const vk=K.vca&&K.vca[0]&&K.pauto['vca:'+K.vca[0].id];
      return{op:window.__op===true,n:(K.vca||[]).length,m:K.tracks.filter(t=>t.vca).length,lane:!!vk&&vk.length===4}})()""")
    ok(pf['op'] and pf['n'] == 2 and pf['m'] == 3 and pf['lane'], 'the opened project saves to .421 and reopens with its VCAs', pf)
    pg.screenshot(path=os.path.join(OUTD, 'ftF32e_dark.png'))
    errs = [l for l in logs if 'F32' in str(l) or 'DAWproject' in str(l) or 'VCA' in str(l)]
    ok(not errs, 'no errors logged', errs)
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
