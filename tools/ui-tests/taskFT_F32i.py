#!/usr/bin/env python3
"""Task FT-F32i (lane I2): track modulators in DAWproject export and import. fortuan/mods.json keeps every modulator with its settings
   and targets (devices, volume, instrument knobs, macro controls) and the Sidechain source; opening the file in Fortuan puts them back on
   the new tracks; targets not in the file are counted; the open song is untouched; the opened project saves to .421 and reopens with them.
   python3 tools/ui-tests/taskFT_F32i.py [index.html] [out dir]"""
import sys, os, json, base64, io, zipfile
from lxml import etree
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task FT-F32i
OUTD = sys.argv[2] if len(sys.argv) > 2 else '.'
XSD = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'feature-lab', 'ft2', 'dawproject')
SONG = r"""(()=>{ensureCtx();const v=mkTrack('inst','venom','Lead','#4c8dff');v.clips.push(mkClip({start:0,len:16,name:'l',notes:[0,4,8,12].map(s=>({p:60,s,l:3,v:.8}))}));
  const k=mkTrack('inst','keys','Keys','#ff8c4c');k.clips.push(mkClip({start:0,len:4,name:'k',notes:[{p:64,s:0,l:2,v:.8}]}));
  const c=mkFx('comp');k.fx.push(c);S.tracks=[v,k];S.bpm=128;const vk=Object.keys(VNP).find(x=>typeof v.inst[x]==='number');window.__vk=vk;
  k.macro={items:[{id:'km1',kind:'dial',x:0,y:0,w:2,h:2,name:'Drive',col:'#3ecf8e',v:.2,routes:[{pid:'t:'+k.id+':vol',a:0,b:1,inv:false,ax:'x'}]}]};
  const l=modNew('lfo');l.p.hz=3.5;l.p.sh=2;l.routes=[{pid:'f:'+k.id+':'+c.id+':threshold',d:.4,b:.3},{pid:'i:'+v.id+':'+vk,d:-.25},{pid:'x:'+k.id+':km1',d:.5},{pid:'f:nope:nope:q',d:.1}];
  const st=modNew('steps');st.off=true;st.p.st[3]=.77;st.routes=[{pid:'t:'+k.id+':vol',d:-.6}];k.mods=[l,st];
  const sd=modNew('side');sd.p.src=k.id;sd.p.th=-30;sd.routes=[{pid:'t:'+v.id+':vol',d:-.8}];v.mods=[sd];
  changed(true);window.__T=n=>S.tracks.find(t=>t.name===n);window.__c=c.id;return vk})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139}); pg.wait_for_timeout(500)
    ok(R("typeof FT_HOOKS.dawproject.mods.read==='function'&&typeof ftF32iExt==='function'"), 'hooks exist')
    vk = R(SONG); ok(bool(vk), 'test song with an LFO, a Steps modulator (off) and a Sidechain', vk)
    pg.wait_for_timeout(800)
    R("window.__mt=modTick;modTick=function(){};1"); pg.wait_for_timeout(300)  # hold the live modulators still while comparing
    before = R("JSON.stringify({t:S.tracks,a:S.pauto},(k,v)=>k[0]==='_'||k==='last'?undefined:v)")
    R("""(()=>{window.__z=null;FT_HOOKS.dawproject.build().then(B=>{window.__rep=B.report;window.__rl=FT_HOOKS.dawproject.report(B.report);return FT_HOOKS.dawproject.pack(B)}).then(x=>{window.__blob=x;return x.arrayBuffer()}).then(a=>{const u=new Uint8Array(a);let s='';
      for(let i=0;i<u.length;i+=32768)s+=String.fromCharCode.apply(null,u.subarray(i,i+32768));window.__z=btoa(s)}).catch(e=>{window.__z='ERR '+e.message});return 1})()""")
    pg.wait_for_function("()=>window.__z", timeout=60000)
    z = R("window.__z"); ok(not z.startswith('ERR'), 'export built', z[:200])
    Z = zipfile.ZipFile(io.BytesIO(base64.b64decode(z)))
    sch = etree.XMLSchema(etree.parse(os.path.join(XSD, 'Project.xsd')))
    doc = etree.fromstring(Z.read('project.xml')); v = sch.validate(doc)
    ok(v, 'project.xml still validates against Project.xsd', '' if v else str(sch.error_log)[:600])
    names = Z.namelist(); ok('fortuan/mods.json' in names and 'fortuan/macros.json' in names, 'fortuan/mods.json is in the file next to macros.json', names)
    J = json.loads(Z.read('fortuan/mods.json'))
    ks = {x['track']: x['list'] for x in J['mods']}
    ok(len(J['mods']) == 2 and sorted(len(x) for x in ks.values()) == [1, 2], 'mods.json: two tracks, three modulators', [len(x) for x in ks.values()])
    lfo = [m for x in ks.values() for m in x if m['type'] == 'lfo'][0]; side = [m for x in ks.values() for m in x if m['type'] == 'side'][0]
    ok(len(lfo['routes']) == 3 and not any('last' in r for r in lfo['routes']) and lfo['p']['hz'] == 3.5 and [r.get('k') for r in lfo['routes']] == [None, 'i', 'x'], 'the LFO keeps its settings and three targets (device, instrument knob, macro)', lfo['routes'])
    ok(side['p']['src'].startswith('T:') and side['p']['src'][2:] in ks, 'the Sidechain source points at the Keys track by its Track id', side['p']['src'])
    rep = R("window.__rep"); rl = ' '.join(R("window.__rl"))
    ok(rep.get('mods') == 3 and rep.get('modLost') == 1, 'report counts: 3 modulators, 1 target lost', [rep.get('mods'), rep.get('modLost')])
    ok('3 modulators are kept for Fortuan 4:2:1' in rl and '1 modulator target is not in the file' in rl, 'the report says so in words', rl[-300:])
    aft = R("JSON.stringify({t:S.tracks,a:S.pauto},(k,v)=>k[0]==='_'||k==='last'?undefined:v)")
    import difflib; dd=[(i,before[i-40:i+60],aft[i-40:i+60]) for i in range(min(len(before),len(aft))) if before[i]!=aft[i]][:1]
    ok(aft == before, 'exporting leaves the open song alone', dd); R('modTick=window.__mt;1')
    rt = R("""(async()=>{const r=await FT_HOOKS.dawproject.read(new File([__blob],'I.dawproject'));const X=r.S,id=n=>X.tracks.find(t=>t.name===n),K=id('Keys'),V=id('Lead');
      const c=(K.fx||[]).find(f=>f.type==='comp'),ms=K.mods||[],l=ms.find(m=>m.type==='lfo'),st=ms.find(m=>m.type==='steps'),sd=(V.mods||[])[0];
      return{n:ms.length,pids:l?l.routes.map(r=>r.pid):[],want:c?['f:'+K.id+':'+c.id+':threshold','i:'+V.id+':'+__vk,'x:'+K.id+':km1']:[],d:l?l.routes.map(r=>r.d):[],b:l&&l.routes[0].b,hz:l&&l.p.hz,
        st:st?[st.off,st.p.st[3],st.routes[0].pid===('t:'+K.id+':vol')]:null,sd:sd?[sd.type,sd.p.src===K.id,sd.p.th,sd.routes[0].pid===('t:'+V.id+':vol'),sd.routes[0].d]:null,rep:FT_HOOKS.dawproject.importReport(r.report)}})()""")
    ok(rt['n'] == 2 and rt['pids'] == rt['want'] and rt['d'] == [.4, -.25, .5] and rt['b'] == .3 and rt['hz'] == 3.5, 'import: the LFO comes back with its targets on the new tracks and devices', rt)
    ok(rt['st'] == [True, .77, True] and rt['sd'] == ['side', True, -30, True, -.8], 'import: the Steps modulator stays off with its steps; the Sidechain follows the new Keys track', rt)
    ok('3 modulators came back with their targets' in ' '.join(rt['rep']), 'import report names the modulators', rt['rep'])
    zb = io.BytesIO(); Zo = zipfile.ZipFile(zb, 'w', zipfile.ZIP_DEFLATED)
    for n in names:
        if not n.startswith('fortuan/'): Zo.writestr(n, Z.read(n))
    Zo.close()
    pg.evaluate("a=>{window.__a=a}", base64.b64encode(zb.getvalue()).decode())
    fo = R("""(async b64=>{const s=atob(b64),u=new Uint8Array(s.length);for(let i=0;i<s.length;i++)u[i]=s.charCodeAt(i);
      const r=await FT_HOOKS.dawproject.read(new File([u],'O.dawproject'));return r.S.tracks.reduce((n,t)=>n+(t.mods||[]).length,0)})(window.__a)""")
    ok(fo == 0, 'without the extras (another app): no modulators', fo)
    R("(async()=>{window.__op=await FT_HOOKS.dawproject.import(new File([__blob],'I.dawproject'))})();1")
    pg.wait_for_function("()=>window.__op!==undefined", timeout=30000); pg.wait_for_timeout(1200)
    pf = R("""(async()=>{const{blob}=await pfPack(curP());const K=(await unpackProject(new File([blob],'z.421'))).project;const k=K.tracks.find(t=>t.name==='Keys'),v=K.tracks.find(t=>t.name==='Lead');
      return{op:window.__op===true,n:(k.mods||[]).length,r:(k.mods||[]).map(m=>m.routes.length),s:(v.mods||[]).map(m=>m.p.src===k.id)}})()""")
    ok(pf['op'] and pf['n'] == 2 and pf['r'] == [3, 1] and pf['s'] == [True], 'the opened project saves to .421 and reopens with its modulators', pf)
    pg.screenshot(path=os.path.join(OUTD, 'ftF32i_dark.png'))
    errs = [l for l in logs if 'F32' in str(l) or 'DAWproject' in str(l) or 'modulator' in str(l)]
    ok(not errs, 'no errors logged', errs)
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
