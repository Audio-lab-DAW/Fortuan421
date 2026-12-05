#!/usr/bin/env python3
"""Task FT-F32a (lane I2): DAWproject export. A song with an instrument, audio (exact float), a group, a return with a pre send,
   the four standard devices, master effects, sections and automation is exported; project.xml and metadata.xml must validate against
   DAWproject 1.0's Project.xsd and MetaData.xsd (tools/feature-lab/ft2/dawproject/), the audio must come back bit for bit, and the
   values (tempo, volume, pan, sends, notes, warps, fades, markers, automation) must match the song.
   python3 tools/ui-tests/taskFT_F32a.py [index.html] [out dir]"""
import sys, os, json, base64, io, zipfile, struct
from lxml import etree
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task FT-F32a
OUTD = sys.argv[2] if len(sys.argv) > 2 else '.'
XSD = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'feature-lab', 'ft2', 'dawproject')
SONG = r"""(()=>{ensureCtx();const sr=48000,b=new AudioBuffer({numberOfChannels:2,length:sr,sampleRate:sr});
  for(let c=0;c<2;c++){const d=b.getChannelData(c);for(let i=0;i<d.length;i++)d[i]=Math.sin(i*(c+1)*0.01)*0.5+(i===7?1.5:0)}const bid=addBuf(b);BUFS.get(bid).name='Vox take';
  const k=mkTrack('inst','pad','Pad','#b583ff');k.clips.push(mkClip({start:4,len:8,off:1,name:'Chords',notes:[{p:60,s:1,l:2,v:.75},{p:64,s:2,l:1,v:.5},{p:67,s:3,l:1,v:.6,m:true}]}));
  k.fx=[mkFx('eq'),mkFx('comp'),mkFx('gate'),mkFx('delay')];k.vol=.5;k.pan=-.5;
  const a=mkTrack('audio',null,'Vox','#4c8dff');a.clips.push(mkClip({start:8,len:2,off:.5,name:'Vox take',buf:bid,dur:1,gain:-3,fi:.25,fo:.5}));
  const g={id:rid(),kind:'group',name:'Bus',color:'#3ecf8e',vol:.9,pan:0,mute:false,solo:false,fx:[mkFx('limit')],clips:[]};a.grp=g.id;
  const r={id:rid(),kind:'return',name:'Verb',color:'#7fd0ff',vol:.7,pan:0,mute:false,solo:false,fx:[mkFx('reverb')],clips:[]};k.sends={[r.id]:.4};k.sendPre={[r.id]:true};
  S.tracks=[k,g,a,r];S.bpm=140;S.master=-6;S.mfx=[mkFx('limit')];S.sections=[{id:rid(),name:'Intro',start:0,len:16,color:'#4cc9f0'},{id:rid(),name:'Drop',start:16,len:16,color:'#ff6b6b'}];
  const cf=k.fx[1];S.pauto={['t:'+k.id+':vol']:[{b:0,v:0},{b:8,v:1,c:.5}],['f:'+k.id+':'+cf.id+':threshold']:[{b:0,v:.5},{b:4,v:1}],'m:master':[{b:0,v:1}],['i:'+k.id+':x']:[{b:0,v:.2}]};
  S.info={title:'Export test',artist:'Fortuan',key:'A minor',tags:['psytrance']};changed(true);window.__ft32={k:k.id,a:a.id,g:g.id,r:r.id,bid,cf:cf.id};return true})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139}); pg.wait_for_timeout(500)
    ok(R("typeof FT_HOOKS.dawproject.build==='function'&&SCA.some(a=>a.id==='file.exportDawproject')"), 'hook and command exist')
    ok(R(SONG), 'test song made')
    R("""(()=>{window.__z=null;FT_HOOKS.dawproject.build().then(B=>{window.__rep=B.report;return FT_HOOKS.dawproject.pack(B)}).then(x=>x.arrayBuffer()).then(a=>{const u=new Uint8Array(a);let s='';
      for(let i=0;i<u.length;i+=32768)s+=String.fromCharCode.apply(null,u.subarray(i,i+32768));window.__z=btoa(s)}).catch(e=>{window.__z='ERR '+e.message});return 1})()""")
    pg.wait_for_function("()=>window.__z", timeout=60000)
    z = R("window.__z"); ok(not z.startswith('ERR'), 'export built', z[:200])
    Z = zipfile.ZipFile(io.BytesIO(base64.b64decode(z)))
    ok(Z.testzip() is None, 'Python zipfile accepts the file')
    names = Z.namelist(); ok(names[0] == 'project.xml' and 'metadata.xml' in names, 'project.xml and metadata.xml', names)
    sch = etree.XMLSchema(etree.parse(os.path.join(XSD, 'Project.xsd')))
    doc = etree.fromstring(Z.read('project.xml'))
    v = sch.validate(doc); ok(v, 'project.xml validates against Project.xsd', '' if v else str(sch.error_log)[:600])
    ms = etree.XMLSchema(etree.parse(os.path.join(XSD, 'MetaData.xsd')))
    md = etree.fromstring(Z.read('metadata.xml')); v = ms.validate(md); ok(v, 'metadata.xml validates against MetaData.xsd', '' if v else str(ms.error_log)[:400])
    ok(md.findtext('Title') == 'Export test' and md.findtext('Artist') == 'Fortuan' and 'A minor' in md.findtext('Comment'), 'song info in metadata.xml')
    ok(doc.find('Transport/Tempo').get('value') == '140' and doc.find('Transport/TimeSignature').get('numerator') == '4', 'tempo 140 and 4/4')
    st = doc.find('Structure'); tops = [t.get('name') for t in st.findall('Track')]
    ok(tops == ['Pad', 'Bus', 'Verb', 'Master'], 'top-level tracks in order, the group holds its track', tops)
    bus = [t for t in st.findall('Track') if t.get('name') == 'Bus'][0]
    ok(bus.get('contentType') == 'tracks' and bus.find('Channel').get('role') == 'submix' and bus.find('Track').get('name') == 'Vox', 'group = folder track with a submix channel')
    vox = bus.find('Track'); ok(vox.find('Channel').get('destination') == bus.find('Channel').get('id'), 'the grouped track goes to the group')
    pad = st.find('Track'); pc = pad.find('Channel'); verb = [t for t in st.findall('Track') if t.get('name') == 'Verb'][0]
    ok(pc.find('Volume').get('value') == '0.5' and pc.find('Pan').get('value') == '0.25' and pc.find('Pan').get('unit') == 'normalized', 'volume linear, pan normalised')
    sd = pc.find('Sends/Send'); ok(sd is not None and sd.get('destination') == verb.find('Channel').get('id') and sd.get('type') == 'pre' and sd.find('Volume').get('value') == '0.4', 'pre send to the return')
    ok(verb.find('Channel').get('role') == 'effect', 'return = effect channel')
    mst = st.findall('Track')[-1].find('Channel'); ok(mst.get('role') == 'master' and abs(float(mst.find('Volume').get('value')) - 10 ** (-6 / 20)) < 1e-6 and mst.find('Devices/Limiter') is not None, 'master channel with its volume and limiter')
    devs = [d.tag for d in pc.find('Devices')]
    ok(devs == ['BuiltinDevice', 'Equalizer', 'Compressor', 'NoiseGate', 'BuiltinDevice'], 'instrument, standard EQ, Compressor, Gate, then a Fortuan device', devs)
    eq = pc.find('Devices/Equalizer'); bands = eq.findall('Band')
    ok(len(bands) == 7 and bands[0].get('type') == 'highPass' and bands[0].find('Freq').get('value') == '30' and bands[2].get('type') == 'bell', 'EQ bands', [x.get('type') for x in bands])
    cp = pc.find('Devices/Compressor'); ok(cp.find('Threshold').get('value') == '-18' and cp.find('Ratio').get('value') == '4' and cp.find('Attack').get('value') == '0.01', 'compressor values in dB, ratio, seconds')
    stf = pc.find('Devices/BuiltinDevice/State').get('path'); ok(stf in names and json.loads(Z.read(stf))['inst']['preset'] == 'pad', 'instrument settings kept in devices/*.json')
    lanes = doc.find('Arrangement/Lanes'); ok(lanes.get('timeUnit') == 'beats', 'arrangement in beats')
    L = {l.get('track'): l for l in lanes.findall('Lanes')}
    pl = L[pad.get('id')]; cl = pl.find('Clips/Clip'); notes = cl.findall('Notes/Note')
    ok(cl.get('time') == '4' and cl.get('duration') == '8' and cl.get('playStart') == '1' and len(notes) == 2 and notes[0].get('key') == '60' and notes[0].get('vel') == '0.75' and notes[0].get('time') == '1', 'MIDI clip: place, offset, notes and velocities; the muted note left out')
    vl = L[vox.get('id')].find('Clips/Clip'); w = vl.find('Warps'); au = w.find('Audio')
    ok(vl.get('time') == '8' and vl.get('playStart') == '0.5' and vl.get('fadeInTime') == '0.25' and vl.get('fadeOutTime') == '0.5', 'audio clip place, offset, fades')
    ws = [(x.get('time'), x.get('contentTime')) for x in w.findall('Warp')]
    ok(au.get('sampleRate') == '48000' and au.get('channels') == '2' and ws == [('0', '0'), ('2.333333333', '1')], 'audio with warps at the song tempo (1 s = 2.333 beats at 140)', ws)
    wav = Z.read(au.find('File').get('path'))
    ref = J(R, "(()=>{const b=BUFS.get(__ft32.bid).buf;return[...b.getChannelData(0).slice(0,16),...b.getChannelData(1).slice(0,16)]})()")
    ok(wav[:4] == b'RIFF' and struct.unpack('<H', wav[20:22])[0] == 3, 'audio is a 32-bit float WAV')
    di = wav.index(b'data') + 8; fr = struct.unpack('<%df' % (2 * 16), wav[di:di + 2 * 16 * 4])
    got = list(fr[0::2]) + list(fr[1::2])
    ok(all(struct.pack('<f', a) == struct.pack('<f', b2) for a, b2 in zip(got, ref)), 'audio bit for bit (with a sample over 1.0)')
    pts = {}
    for l in lanes.findall('Lanes'):
        for P in l.findall('Points'):
            pts[P.find('Target').get('parameter')] = [(q.get('time'), q.get('value')) for q in P.findall('RealPoint')]
    vid = pc.find('Volume').get('id'); ok(vid in pts and pts[vid][0] == ('0', '0') and pts[vid][-1][0] == '8' and abs(float(pts[vid][-1][1]) - 1.9952623) < 1e-6, 'volume automation as linear gain (FT-F32f: with pieces in between)', pts.get(vid))
    th = [x for x in cp.find('Parameters') if x.get('name') == 'threshold'][0]
    ok(th.get('id') in pts and len(pts[th.get('id')]) == 2, 'device knob automation targets the device parameter')
    ok(mst.find('Volume').get('id') in pts, 'master volume automation')
    mk = [(m.get('time'), m.get('name')) for m in doc.findall('Arrangement/Markers/Marker')]; ok(mk == [('0', 'Intro'), ('16', 'Drop')], 'sections become markers', mk)
    rep = J(R, "FT_HOOKS.dawproject.report(window.__rep)")
    ok(any('Soft pad' in x for x in rep) and any('Echo delay' in x for x in rep) and any('curve' in x for x in rep) and any('clip gain' in x for x in rep) and any('instrument knob' in x for x in rep), 'the report names what other apps will not get', rep)
    ok(R("JSON.stringify(S.tracks.map(t=>t.name))") == '["Pad","Bus","Vox","Verb"]', 'the song itself is unchanged')
    # the export as the user runs it (no save window here: the browser download), and the report dialog
    R("window.showSaveFilePicker=undefined;ftF32Export();1")
    pg.wait_for_timeout(2500)
    ok(R("[...document.querySelectorAll('*')].some(e=>e.children.length<3&&/DAWproject exported/.test(e.textContent||''))"), 'the report dialog opens')
    pg.screenshot(path=os.path.join(OUTD, 'ftF32a_dark.png'))
    pg.emulate_media(color_scheme='light'); R("(()=>{UI.tmFollow=true;try{tmApply('blueprint')}catch(e){}})()"); pg.wait_for_timeout(1500)
    pg.screenshot(path=os.path.join(OUTD, 'ftF32a_light.png'))
    errs = [l for l in logs if 'F32' in str(l) or 'ftF32' in str(l)]
    ok(not errs, 'no errors logged', errs)
    b.close()
print('%d/%d' % (N[0] - len(FAIL), N[0]))
sys.exit(1 if FAIL else 0)
