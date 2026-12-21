#!/usr/bin/env python3
"""Task CPP stage 1: the waveform analysis from 421Thalamus's job threads. The page's peaks() and dsBandJob() go through a test engine
   (alajob, the engine's own job code, behind a stand-in for the desktop bridge) and must give exactly the page's own numbers; the
   audio is sent once per buffer; an engine error falls back to the page's function; a save never writes an unfilled picture.
   Stage 4: Audio to MIDI's analysis and the Pitch Editor from the engine. Stage 3a/3b: the warp worker's Smooth, Texture, Beats and Complex renders from the engine. Stage 2: hits, the sample browser's listening and the loudness map's cells from the same engine.
   ALAJOB=<path to alajob> python3 tools/ui-tests/taskCPP.py [index.html]   (AL_CHROME=/usr/bin/google-chrome)"""
# for: task CPP
import sys, os, json, struct, subprocess, tempfile
import numpy as np
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
BIN = os.environ.get('ALAJOB', 'native/build/alajob')
TMP = tempfile.mkdtemp(prefix='cpp-'); WR = {}; CNT = {'writes': 0, 'jobs': 0, 'fail': 0, 'kj': 0}
def job(kind, srcd, o):
    try: return job1(kind, srcd, o)
    except Exception as x: print('job error', repr(x)[:300], flush=True); raise
def job1(kind, srcd, o):
    CNT['jobs'] += 1
    if CNT['fail']: return {'ok': False, 'error': 'test failure'}
    if not srcd.get('tmp'): CNT['kj'] += 1
    key = 'tmp%d' % CNT['jobs'] if srcd.get('tmp') else srcd['key']; f = os.path.join(TMP, key + '.wav')
    if key not in WR or srcd.get('tmp'):
        if not srcd.get('ch'): return {'ok': False, 'error': 'unknown audio', 'need': True}
        import base64; ch = np.stack([np.frombuffer(base64.b64decode(x), dtype='<f4') for x in srcd['ch']]); n = ch.shape[1]; c = ch.shape[0]  # bits as they are (JSON would turn -0 into 0); n = ch.shape[1]; c = ch.shape[0]
        with open(f, 'wb') as h:
            h.write(b'RIFF' + struct.pack('<I', 36 + n * c * 4) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 3, c, int(srcd['sr']), int(srcd['sr']) * c * 4, c * 4, 32) + b'data' + struct.pack('<I', n * c * 4))
            h.write(ch.T.astype('<f4').tobytes())
        if not srcd.get('tmp'): WR[key] = 1; CNT['writes'] += 1
    out = os.path.join(TMP, 'out.f32'); msg = dict(o); msg.update(kind=kind, **{'in': f, 'out': out})
    r = json.loads(subprocess.check_output([BIN, json.dumps(msg)]))
    a = np.fromfile(out, dtype='<f4'); parts = {}; at = 0
    import base64
    for nm, ln in r['parts']: parts[nm] = base64.b64encode(a[at:at + ln].tobytes()).decode(); at += ln
    r['parts'] = parts; return r
STUB = """(()=>{const A={job:async(k,s,o)=>{const r=await window.__cppJob(k,{key:s.key,tmp:s.tmp,sr:s.sr,ch:s.ch?s.ch.map(a=>{const u=new Uint8Array(a.buffer,a.byteOffset,a.length*4);let t='';for(let i=0;i<u.length;i+=32768)t+=String.fromCharCode.apply(null,u.subarray(i,i+32768));return btoa(t)}):null},o);
   if(r&&r.parts)for(const n in r.parts){const t=atob(r.parts[n]),u=new Uint8Array(t.length);for(let i=0;i<t.length;i++)u[i]=t.charCodeAt(i);r.parts[n]=new Float32Array(u.buffer)}return r},cmd:async()=>({ok:true}),live(){},pv(){},mpe(){},on(){return()=>{}}};
 nbApi=()=>A;NBE.on=true;return typeof cppStat})()"""
MK = """(()=>{const sr=48000,n=sr*6+11,b=ctx.createBuffer(2,n,sr),L=b.getChannelData(0),R=b.getChannelData(1);let s=421;const r=()=>{s=(s*1664525+1013904223)>>>0;return s/4294967296};
 for(let i=0;i<n;i++){const t=i/sr,bt=t%.5;L[i]=(r()*2-1)*.3*Math.exp(-bt*6)+.4*Math.sin(2*Math.PI*55*t);R[i]=.6*Math.sin(2*Math.PI*(40*t+300*t*t))}window.__B=b;return n})()"""
CMP = "((a,b)=>{if(!a||!b||a.length!==b.length)return -1;const x=new Uint32Array(a.buffer,a.byteOffset,a.length),y=new Uint32Array(b.buffer,b.byteOffset,b.length);let d=0;for(let i=0;i<x.length;i++)if(x[i]!==y[i])d++;return d})"
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    b, pg, logs, R = boot(p)
    pg.expose_function('__cppJob', job)
    ok(R(STUB) == 'function', 'the CPP block is in the page and the test engine is wired')
    R(MK)
    # the page's own numbers first (engine off)
    R("(()=>{UI.cppX=false;window.__J=peaks(__B);const e={t0:performance.now()};dsBandJob(__B,__J.length/2,e);window.__JE=e;return 1})()")
    pg.wait_for_function("()=>AudioLab.run('__JE.ok')", timeout=60000)
    R("UI.cppX=true;0")
    ok(R("cppOn('Wave')") is True, 'the stage is on with the engine on')
    R("(()=>{window.__P=peaks(__B);window.__P0=Array.from(__P.subarray(0,8));return 1})()")
    ok(R("__P0.every(v=>v===0)&&__P.length===4000"), 'peaks() answers at once with a picture still to fill', R("JSON.stringify(__P0)"))
    pg.wait_for_function("()=>AudioLab.run('!CPP.pend.has(__P)')", timeout=30000)
    ok(R(CMP + "(__P,__J)") == 0 and R(CMP + "(__P.ch[0],__J.ch[0])") == 0 and R(CMP + "(__P.ch[1],__J.ch[1])") == 0, 'engine peaks = the page\'s peaks, every float (mix and both channels)')
    R("(()=>{const e={t0:performance.now()};dsBandJob(__B,__P.length/2,e);window.__E=e;return 1})()")
    pg.wait_for_function("()=>AudioLab.run('__E.ok')", timeout=30000)
    d = J(R, "[0,1].map(k=>" + CMP + "(__E.ch[k],__JE.ch[k])).concat([0,1].map(k=>" + CMP + "(__E.rch[k],__JE.rch[k])),[" + CMP + "(__E.mono,__JE.mono)," + CMP + "(__E.rmono,__JE.rmono)])")
    ok(d == [0] * 6 and R("__E.eng") == 1, 'engine bands and loudness body = the page\'s, every float (bands, body, mono)', d)
    ok(CNT['writes'] == 1 and CNT['kj'] == 2, 'the audio went to the engine once for two jobs', CNT)
    ok(R("NBE.sentKeys.has(nbKey(__B))") is True, 'the project send knows the audio is there (never sent again)')
    # an engine error: the page's own function fills the picture
    CNT['fail'] = 1
    R("(()=>{window.__F=peaks(__B);const e={t0:performance.now()};dsBandJob(__B,__F.length/2,e);window.__FE=e;return 1})()")
    pg.wait_for_function("()=>AudioLab.run('!CPP.pend.has(__F)&&__FE.ok')", timeout=60000)
    ok(R(CMP + "(__F,__J)") == 0 and R(CMP + "(__FE.mono,__JE.mono)") == 0 and not R("__FE.eng"), 'an engine error falls back to the page\'s functions, same numbers')
    CNT['fail'] = 0
    # a save before the engine's answer fills the picture first
    R("(()=>{CPP.q.set(nbKey(__B),new Promise(()=>{}));window.__S=peaks(__B);const u=pfPeaksEnc(__S,__B.length);window.__SU=u.length;return 1})()")
    ok(R("!CPP.pend.has(__S)") and R(CMP + "(__S,__J)") == 0, 'a save in between fills the picture with the page\'s function (never empty in a file)')
    R("CPP.q.clear();0")
    # short audio stays on the page
    R("(()=>{const b=ctx.createBuffer(1,48000,48000);b.getChannelData(0).fill(.5);window.__T=peaks(b);return 1})()")
    ok(not R("CPP.pend.has(__T)") and R("__T[1]") > .49, 'short audio stays on the page (no engine trip)')
    # stage 2: hits (the warp worker's answer against the engine's)
    R("(()=>{BUFS.set('cppT',{buf:__B,name:'t'});UI.cppHits=false;wrpOns({buf:'cppT'});return 1})()")
    pg.wait_for_function("()=>AudioLab.run('Array.isArray(WRPON.get(\\'cppT\\'))&&WRPDR.has(\\'cppT\\')')", timeout=60000)
    R("(()=>{window.__HW=JSON.stringify([WRPON.get('cppT'),WRPDR.get('cppT')]);WRPON.delete('cppT');WRPDR.delete('cppT');UI.cppHits=true;window.__J0=CPP.st.jobs;wrpOns({buf:'cppT'});return 1})()")
    pg.wait_for_function("()=>AudioLab.run('Array.isArray(WRPON.get(\\'cppT\\'))&&WRPDR.has(\\'cppT\\')')", timeout=60000)
    ok(R("JSON.stringify([WRPON.get('cppT'),WRPDR.get('cppT')])===__HW&&CPP.st.jobs===__J0+1"), 'engine hits and drum score = the warp worker\'s, every number', R("__HW.slice(0,80)"))
    # stage 2: the sample browser's listening of a file (key, colour, sound words) against the page's
    R("""(()=>{const b=__B,n=b.length,sr=b.sampleRate,d=new DataView(new ArrayBuffer(44+n*8));const w=(o,s)=>{for(let i=0;i<s.length;i++)d.setUint8(o+i,s.charCodeAt(i))};
      w(0,'RIFF');d.setUint32(4,36+n*8,true);w(8,'WAVEfmt ');d.setUint32(16,16,true);d.setUint16(20,3,true);d.setUint16(22,2,true);d.setUint32(24,sr,true);d.setUint32(28,sr*8,true);d.setUint16(32,8,true);d.setUint16(34,32,true);w(36,'data');d.setUint32(40,n*8,true);
      const L=b.getChannelData(0),R=b.getChannelData(1);for(let i=0;i<n;i++){d.setFloat32(44+i*8,L[i],true);d.setFloat32(48+i*8,R[i],true)}window.__WF=new File([d.buffer],'loop 120 bpm.wav');return 1})()""")
    R("(async()=>{UI.cppListen=false;window.__LP=JSON.stringify(await sbxAnalyseFile({n:'loop 120 bpm.wav'},__WF));UI.cppListen=true;window.__J1=CPP.st.jobs;window.__LE=JSON.stringify(await sbxAnalyseFile({n:'loop 120 bpm.wav'},__WF));return 1})()")
    pg.wait_for_function("()=>AudioLab.run('!!window.__LE')", timeout=60000)
    ok(R("__LE===__LP&&__LP.length>20&&CPP.st.jobs>__J1"), 'engine listening of a sample = the page\'s (key, colour, words, fingerprint)', R("(()=>{const a=JSON.parse(__LE),b=JSON.parse(__LP);return Object.keys(b).filter(k=>JSON.stringify(a[k])!==JSON.stringify(b[k])).map(k=>k+':'+JSON.stringify(a[k])+' vs '+JSON.stringify(b[k])).join(' ; ')+' jobs '+(CPP.st.jobs-__J1)})()"))
    # stage 2: the loudness map's cells come from the engine; mapAnalyze asks for them
    R("(async()=>{const P=await cppMapCells(__B,48000,100.5,1462.3,150,.1,.6);window.__MC=P?Object.keys(P).map(k=>k+P[k].length).join(','):'null'})();0")
    pg.wait_for_function("()=>AudioLab.run('!!window.__MC')", timeout=30000); m = R("__MC")
    ok(m == 'mn150,mx150,lo150,md150,hi150,ms150,pk150,cn150', 'the map job answers eight cell arrays of the asked size', m)
    ok(open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read().count("await cppMapCells(buf,sr,") == 1, 'mapAnalyze asks the engine for a piece\'s cells')
    CNT['fail'] = 1
    R("window.__MC=0;(async()=>{window.__MC=String(await cppMapCells(__B,48000,100.5,1462.3,150,.1,.6))})();0"); pg.wait_for_function("()=>AudioLab.run('!!window.__MC')", timeout=30000)
    ok(R("__MC") == 'null', 'an engine error leaves the map to measure the piece itself')
    CNT['fail'] = 0
    # stage 3a: warp renders (Smooth, Beats) through the worker's door go to the engine and come back through warpDone, same samples
    WR3 = """((mode,o,tag)=>{const B=__B,chs=[B.getChannelData(0).slice(),B.getChannelData(1).slice()],d=B.length/B.sampleRate,pts=[{s:0,t:0},{s:d*.5,t:d*.6},{s:d,t:d*1.2}];
      const id='cpp'+tag;window['__W'+tag]=null;const _wd=warpDone;warpDone=function(e){if(e&&e.data&&e.data.id===id){window['__W'+tag]=e.data;warpDone=_wd;return}return _wd.apply(this,arguments)};
      const w=warpWorker(),lis=e=>{if(e.data&&e.data.id===id){window['__W'+tag]=e.data;w.removeEventListener('message',lis)}};w.addEventListener('message',lis);w.postMessage({o,id,key:'k'+tag,cid:0,buf:'cppT',mode,q:'',chs,sr:B.sampleRate,pts,part:false,beats:4},chs.map(a=>a.buffer));return 1})"""
    for tag, mode, o in [('a', '', 'null'), ('b', 'beats', 'null'), ('c', '', '{tex:1,g:60,f:.25}')]:
        R("UI.cppWarp=false;" + WR3 + "('%s',%s,'%sw')" % (mode, o, tag))
        pg.wait_for_function("()=>AudioLab.run('!!window.__W%sw')" % tag, timeout=120000)
        R("UI.cppWarp=true;window.__J3=CPP.st.jobs;" + WR3 + "('%s',%s,'%se')" % (mode, o, tag))
        pg.wait_for_function("()=>AudioLab.run('!!window.__W%se')" % tag, timeout=120000)
        d = J(R, "[0,1].map(k=>" + CMP + "(__W%se.out[k],__W%sw.out[k]))" % (tag, tag))
        ok(d == [0, 0] and R("CPP.st.jobs>__J3&&JSON.stringify(__W%se.ons)===JSON.stringify(__W%sw.ons)" % (tag, tag)), 'engine warp render (%s) = the worker\'s, every sample' % (mode or o), d)
    # stage 3b: Complex through the same door: the engine's native Signalsmith against the worker's WebAssembly core (same by ear:
    # equal length, the first 0.1 s to the float's rounding)
    for tag, q in [('x', ''), ('y', 'h')]:
        R("UI.cppCx=false;" + WR3.replace("mode,q:''", "mode,q:'%s'" % q) + "('cx',null,'%sw')" % tag)
        pg.wait_for_function("()=>AudioLab.run('!!window.__W%sw')" % tag, timeout=120000)
        R("UI.cppCx=true;window.__J3=CPP.st.jobs;" + WR3.replace("mode,q:''", "mode,q:'%s'" % q) + "('cx',null,'%se')" % tag)
        pg.wait_for_function("()=>AudioLab.run('!!window.__W%se')" % tag, timeout=120000)
        d = J(R, "[0,1].map(k=>{const a=__W%se.out[k],b=__W%sw.out[k];if(!a||!b||a.length!==b.length)return -1;let e=0,x=0;const n=Math.round(48000*.1);for(let i=0;i<n;i++){e+=b[i]*b[i];x+=(a[i]-b[i])**2}return x?Math.round(10*Math.log10(e/x)):999})" % (tag, tag))
        ok(min(d) >= 90 and R("CPP.st.jobs>__J3&&__W%se.mode==='cx'&&__W%sw.mode==='cx'" % (tag, tag)), 'engine Complex%s = the worker\'s core by ear (same length, start within the float\'s rounding, dB)' % (' High' if q else ''), d)
    # stage 4: Audio to MIDI's analysis and the Pitch Editor's analysis + render through their own doors, against their workers
    R("""(async()=>{const x=__B.getChannelData(0).slice(0,48000*3);UI.cppA2m=false;const a=await a2dCore(x.slice(),48000);UI.cppA2m=true;window.__J4=CPP.st.jobs;const b=await a2dCore(x.slice(),48000);
      const K=['rms','f0','ap','flux','sal','band','flat','env'];window.__A4=K.map(k=>(%s)(a[k],b[k])).concat([a.F===b.F&&a.NB===b.NB&&a.EH===b.EH&&a.dur===b.dur?0:1,CPP.st.jobs>__J4?0:1])})();0""" % CMP)
    pg.wait_for_function("()=>AudioLab.run('!!window.__A4')", timeout=120000)
    ok(J(R, "__A4") == [0] * 10, 'engine Audio to MIDI analysis = the worker\'s (8 arrays, sizes, every float)', J(R, "__A4"))
    R("""(async()=>{const sr=48000,x=__B.getChannelData(0).slice(0,sr*2);UI.cppCpe=false;const a=await cpeCall('an',{x:x.slice(),sr},[]);UI.cppCpe=true;const b=await cpeCall('an',{x:x.slice(),sr},[]);
      const F=a.F,cv=new Float32Array(F).fill(NaN);for(let f=0;f<F;f++)if(a.f0[f]>30&&a.ap[f]<.5)cv[f]=69+12*Math.log2(a.f0[f]/440);
      const n=[{a:.1*sr,b:.9*sr,p:40,d:.5,dr:.5,vb:.5,fm:1,g:-2,pl:null},{a:1.1*sr,b:1.8*sr,p:43,d:0,dr:0,vb:1,fm:0,g:0,pl:[0,1,null,.5]}],mk=()=>({chs:[__B.getChannelData(0).slice(0,sr*2),__B.getChannelData(1).slice(0,sr*2)],sr,cv:cv.slice(),hop:256,o0:1024,n,tm:[[0,0],[1.1*sr,1.15*sr],[1.8*sr,1.85*sr],[sr*2,sr*2]]});
      UI.cppCpe=false;let o=mk();const ra=await cpeCall('r',o,[...o.chs.map(q=>q.buffer),o.cv.buffer]);UI.cppCpe=true;window.__J4=CPP.st.jobs;o=mk();const rb=await cpeCall('r',o,[]);
      window.__C4=['f0','ap','rms','flux'].map(k=>(%s)(a[k],b[k])).concat([0,1].map(k=>(%s)(ra[k],rb[k])),[CPP.st.jobs>=__J4+1?0:1])})();0""" % (CMP, CMP))
    pg.wait_for_function("()=>AudioLab.run('!!window.__C4')", timeout=120000)
    ok(J(R, "__C4") == [0] * 7, 'engine Pitch Editor analysis and render = the worker\'s, every float', J(R, "__C4"))
    st = J(R, "cppStat()"); print(st)
    R("NBE.on=false;0")
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', [l for l in logs if 'pageerror' in l][:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
