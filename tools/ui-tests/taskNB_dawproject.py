#!/usr/bin/env python3
"""Task NB dawproject (FT-F32b's 'NB needs'): VST3 plug-ins named in a DAWproject come in for 421Brain. A scanned VST3 instrument
   and effect (deviceID in any case, with dashes) load with their .vstpreset state turned into the engine's ALV3 form; a plug-in
   that is not installed, CLAP and VST2 stay left out and named; without a scan nothing changes but the report says to scan.
   python3 tools/ui-tests/taskNB_dawproject.py [index.html] [out dir]"""
import sys, os, json, base64, io, zipfile, struct
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
# for: task NB
UI = '0123456789ABCDEF0123456789ABCDEF'; UE = 'FEDCBA9876543210FEDCBA9876543210'
def vstpreset(cid, comp, cont):
    body = comp + cont; lo = 48 + len(body)
    h = b'VST3' + struct.pack('<i', 1) + cid.encode() + struct.pack('<q', lo)
    lst = b'List' + struct.pack('<i', 2) + b'Comp' + struct.pack('<qq', 48, len(comp)) + b'Cont' + struct.pack('<qq', 48 + len(comp), len(cont))
    return h + body + lst
COMP, CONT = b'component state \x00\x01\x02', b'ctl'
ALV3 = base64.b64encode(b'ALV3' + struct.pack('<I', len(COMP)) + COMP + struct.pack('<I', len(CONT)) + CONT).decode()
X = f"""<?xml version="1.0" encoding="UTF-8"?>
<Project version="1.0"><Application name="Other DAW" version="1"/><Transport><Tempo id="tp" unit="bpm" value="120"/></Transport>
<Structure>
 <Track id="t1" name="Synth" contentType="notes"><Channel id="c1" role="regular"><Devices>
  <Vst3Plugin id="d1" deviceName="Big Synth" deviceRole="instrument" deviceID="{UI.lower()[:8]}-{UI.lower()[8:]}"><State path="plugins/synth.vstpreset"/></Vst3Plugin>
  <Vst3Plugin id="d2" deviceName="Space Verb" deviceRole="audioFX" deviceID="{UE}"><Enabled id="d2e" value="false"/></Vst3Plugin>
  <Vst3Plugin id="d3" deviceName="Not Here" deviceRole="audioFX" deviceID="11111111111111111111111111111111"/>
  <ClapPlugin id="d4" deviceName="Clappy" deviceRole="audioFX" deviceID="com.x.y"/></Devices><Volume id="v1" value="0.8"/></Channel></Track>
 <Track id="tm" name="Master" contentType="audio"><Channel id="cm" role="master"><Volume id="vm" value="1"/></Channel></Track>
</Structure><Arrangement id="ar"><Lanes id="l0" timeUnit="beats"/></Arrangement></Project>"""
zb = io.BytesIO(); Z = zipfile.ZipFile(zb, 'w', zipfile.ZIP_DEFLATED)
Z.writestr('project.xml', X); Z.writestr('plugins/synth.vstpreset', vstpreset(UI, COMP, CONT)); Z.close()
FB = base64.b64encode(zb.getvalue()).decode()
LIST = json.dumps({'at': 1, 'bad': [], 'plugins': [{'name': 'Big Synth', 'vendor': 'V', 'uid': UI, 'path': '/x/Big.vst3', 'instrument': True, 'effect': False},
                                                  {'name': 'Space Verb', 'vendor': 'V', 'uid': UE, 'path': '/x/Verb.vst3', 'instrument': False, 'effect': True}]})
RD = """(async()=>{const u=Uint8Array.from(atob(__nbfb),c=>c.charCodeAt(0));const r=await FT_HOOKS.dawproject.read(new File([u],'P.dawproject'));
  const t=r.S.tracks.find(x=>x.name==='Synth');return{pre:t.inst.preset,v:t.inst.vst3||null,fx:t.fx.map(f=>({type:f.type,on:f.on,p:f.p})),rep:FT_HOOKS.dawproject.importReport(r.report)}})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R("window.__nbfb='" + FB + "'")
    ok(R("typeof FT_HOOKS.dawproject.plug==='function'&&typeof FT_HOOKS.dawproject.plugPre==='function'"), 'hooks installed on FT_HOOKS.dawproject')
    R("NBV.list=null"); a = R(RD)
    ok(a['pre'] == 'saw' and not a['fx'], 'no scan: stand-in and nothing added, as before', [a['pre'], a['fx']])
    ok(any('VST3 scan' in l for l in a['rep']) and 'Big Synth (VST3)' in ' '.join(a['rep']) and 'Clappy (CLAP)' in ' '.join(a['rep']), 'no scan: the report names them and says to scan', a['rep'])
    R("NBV.list=" + LIST); c = R(RD)
    v = c['v'] or {}
    ok(c['pre'] == 'vst3' and v.get('path') == '/x/Big.vst3' and v.get('uid') == UI and v.get('key'), 'the instrument comes in as the scanned VST3 (id in any case, dashes)', v)
    ok(v.get('state') == ALV3, 'its .vstpreset becomes the engine state (ALV3: Comp and Cont)', [str(v.get('state'))[:40], ALV3[:40]])
    ok(len(c['fx']) == 1 and c['fx'][0]['type'] == 'vst3' and c['fx'][0]['on'] is False and c['fx'][0]['p'].get('path') == '/x/Verb.vst3' and 'state' not in c['fx'][0]['p'], 'the effect comes in, switched off as saved, default state', c['fx'])
    rep = ' '.join(c['rep'])
    ok('VST3 plug-ins loaded for 421Thalamus: Big Synth, Space Verb (default sound)' in rep and 'Not Here (VST3)' in rep and 'Clappy (CLAP)' in rep and 'VST3 scan' not in rep, 'report: loaded ones, the missing one and CLAP', c['rep'])
    ok(R("nbDpPreset(new Uint8Array([1,2,3]))===null&&nbDpPreset(new TextEncoder().encode('VST3'+'0'.repeat(60))).alv3===null"), 'damaged presets are refused without an error')
    ok(R("(()=>{const t=mkTrack('inst','vst3','x');return t.inst.preset==='vst3'})()"), 'a vst3 instrument track can be made')
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print(('PASS ' if not FAIL else 'FAIL ') + f'{N[0] - len(FAIL)}/{N[0]}'); sys.exit(1 if FAIL else 0)
