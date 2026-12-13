#!/usr/bin/env python3
"""task BMK: Fortuan Benchmark project + automatic performance run (Settings > General > Developer).
Idempotent: python3 tools/edits/bmk/bmk_edit.py [index.html]. The block goes at the end of the app's main block."""
import sys, pathlib
here = pathlib.Path(__file__).resolve().parent
p = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else here.parents[2] / 'index.html')
s = p.read_text()
START, END = '/* ===== task BMK (Ilja, 13 Dec 2026', '/* ===== end task BMK ===== */\n'
R = [
 # the performance report's ring holds a whole benchmark pass (about 130 s) at 240 Hz and more
 ("const LTP_N=32768;", "const LTP_N=65536;/* task BMK: a whole benchmark pass at 240 Hz (was 32768) */"),
 # PR2 report: benchmark file name, header, lean trace
 ("name='Fortuan perf '+VERSION+' '+stamp", "name=(typeof bmkName==='function'&&bmkName(stamp))||'Fortuan perf '+VERSION+' '+stamp"),
 ("let txt=await _rep.apply(this,arguments);", "let txt=await _rep.apply(this,arguments);if(typeof bmkHead==='function')txt=bmkHead(txt);"),
 # found by the benchmark's zoom step: the light engine (outside the main block) read UI, which is not global there; every zoom end threw
 ("if(window.pcuFirst&&UI.pcuFirst!==false)window.pcuFirst(go);else go()", "if(window.pcuFirst&&(typeof UI==='undefined'||UI.pcuFirst!==false))window.pcuFirst(go);else go()"),
 ("D.perf.traceStart().then", "D.perf.traceStart(typeof bmkTrOpt==='function'?bmkTrOpt():undefined).then"),
]
if START in s:
    a = s.index(START); b = s.index(END, a) + len(END)
    s = s[:a] + s[b:]
for x, y in R:
    if y in s:
        continue
    n = s.count(x)
    if n != 1:
        sys.exit(f'anchor found {n} times: {x[:80]}')
    s = s.replace(x, y)
anchor = "}\n\n{const u=document.querySelector('#bUndo')"
if s.count(anchor) != 1:
    sys.exit('main block end anchor missing')
blk = (here / 'bmk_block.js').read_text()
if not blk.endswith('\n'):
    blk += '\n'
s = s.replace(anchor, blk + anchor)
p.write_text(s)
print('task BMK applied')
