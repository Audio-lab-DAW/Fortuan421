#!/usr/bin/env python3
"""Task PM 6a: INS.fft / INS.fftB reuse an analyser's last bins while its AudioContext stands still.
Re-runnable edit of index.html with asserted anchors.  python3 tools/perf/pm/pm6a.py [index.html]
While 421Thalamus plays, the web engine's AudioContext is suspended (task PW): its currentTime does not move, so Chromium's
analyser does no new FFT and getFloatFrequencyData only converts the same magnitudes to dB again (16384 bins at the Map strip's
size, every draw). When the read would reach Chromium's own analyser (no 421Thalamus master samples, no analysis-device tap:
nbMUse/nbTpUse) and the context is not running (its own state and clock, not task PW's stand-ins) and its currentTime equals the one of the last native read of this analyser,
the kept array already holds exactly what the call would return. Running context, the engine's samples and taps: unchanged."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag, n=1):
    global s
    if new in s and old not in s: print(tag, 'already applied'); return
    assert s.count(old) == n, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')
rep("if(!INS._ok(an,'_insF',now)){an.getFloatFrequencyData(c);an._insFf=FRN;an._insFt=now;INS.nfft++}",
    "if(!INS._ok(an,'_insF',now)){if(!pm6aSame(an,'_pmF'))an.getFloatFrequencyData(c);an._insFf=FRN;an._insFt=now;INS.nfft++}/* task PM 6a */",
    'PM6A fft')
rep("if(!INS._ok(an,'_insB',now)){an.getByteFrequencyData(c);an._insBf=FRN;an._insBt=now;INS.nfft++}",
    "if(!INS._ok(an,'_insB',now)){if(!pm6aSame(an,'_pmB'))an.getByteFrequencyData(c);an._insBf=FRN;an._insBt=now;INS.nfft++}/* task PM 6a */",
    'PM6A fftB')
HELP = ("/* ===== task PM 6a (lane PM): an analyser's bins are not read again while its AudioContext stands still (tools/perf/pm/pm6a.py).\n"
"   pm6aSame(an,k) is true when the read would go to Chromium's own analyser (no 421Thalamus master samples: nbMUse, no analysis-device\n"
"   tap: nbTpUse), the context is not running and its currentTime is the one of this analyser's last native read: Chromium then does\n"
"   no new FFT and would return the same values, which INS.fft keeps. Otherwise it notes the time (or forgets it) and the read happens. ===== */\n"
"const PM6A={same:0,reads:0,d:null};\n"
"function pm6aSame(an,k){let nat=true;try{if(typeof nbTpUse==='function'&&nbTpUse(an))nat=false;else if(typeof nbMUse==='function'){const u=nbMUse(an);if(u&&u.id==='@m')nat=false}}catch(e){nat=false}\n"
"  const x=an.context;let t=0,st='';try{if(!PM6A.d){const P=BaseAudioContext.prototype;PM6A.d=[Object.getOwnPropertyDescriptor(P,'currentTime').get,Object.getOwnPropertyDescriptor(P,'state').get]}\n"
"    t=PM6A.d[0].call(x);st=PM6A.d[1].call(x)}catch(e){nat=false}/* the context's own clock and state: task PW's rest shows a moving clock and 'running' */\n"
"  if(!nat||!x||st==='running'||UI.pm6a===false){an[k]=null;PM6A.reads++;return false}\n"
"  const f=an.fftSize+'|'+an.smoothingTimeConstant+'|'+an.minDecibels+'|'+an.maxDecibels;if(an[k]&&an[k][0]===t&&an[k][1]===f){PM6A.same++;return true}an[k]=[t,f];PM6A.reads++;return false}\n"
"/* ===== end of task PM 6a ===== */\n")
anchor = "const INS={nfft:0,ntd:0,"
if 'const PM6A=' in s: print('PM6A helpers already applied')
else: rep(anchor, HELP + anchor, 'PM6A helpers')
open(F, 'w', encoding='utf-8').write(s)
