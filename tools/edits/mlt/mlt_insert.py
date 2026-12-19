#!/usr/bin/env python3
"""task MLT (19 Dec 2026): Monolith ('mlth'), a modeling synth (exciter into modal bands and a waveguide object) that plays in the web
engine and in 421Thalamus (native/instruments/mlth.cpp). Puts the block (mlt_presets.json as MLTPRESETS + mlt_core.js + mlt_page.js)
after '/* ===== end task FWE ===== */' in index.html and lets the physical family's preset-row Preview play it. Idempotent: run it
again on a fresh index.html after a rebase.   python3 tools/edits/mlt/mlt_insert.py [index.html]"""
import json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
A, Z = '/* ===== task MLT: Monolith', '/* ===== end task MLT ===== */'
if A in s:
    a = s.index(A); z = s.index(Z) + len(Z) + 1; s = s[:a] + s[z:]
rd = lambda n: open(os.path.join(HERE, n), encoding='utf-8').read().strip() + '\n'
pre = json.dumps(json.load(open(os.path.join(HERE, 'mlt_presets.json'), encoding='utf-8')), separators=(',', ':'), ensure_ascii=False)
block = (A + ' (mlth), a modeling synth: Impact and Noise excite 8 tuned Modal bands and a waveguide Object (string, tube, plate,\n'
         '   membrane, box, spring), in parallel or one into the other. The core is native/instruments/mlth.cpp line for line (same samples\n'
         '   in the web engine and 421Thalamus; check tools/native-lab/mlt_check.py, UI test tools/ui-tests/taskMLT.py). Edit tools/edits/mlt/\n'
         '   and re-run mlt_insert.py. Off switch for the web sound UI.mltOn=false. ===== */\n'
         'const MLTPRESETS=' + pre + ';\n' + rd('mlt_core.js') + rd('mlt_page.js') + Z + '\n')
anchor = '/* ===== end task FWE ===== */\n'
assert s.count(anchor) == 1, 'anchor'
s = s.replace(anchor, anchor + block)
EDITS = [("const t=curT(),ty=t&&t.inst&&t.inst.preset;if(ty!=='rmat'&&ty!=='fila')return;", "const t=curT(),ty=t&&t.inst&&t.inst.preset;if(ty!=='rmat'&&ty!=='fila'&&ty!=='mlth')return;", 1)]
for old, new, n in EDITS:
    if new in s: continue
    if s.count(old) < n: raise SystemExit('anchor not found: ' + old[:70])
    s = s.replace(old, new, n)
open(P, 'w', encoding='utf-8').write(s)
print('task MLT block in', P, len(block), 'chars')
