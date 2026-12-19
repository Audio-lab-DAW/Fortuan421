#!/usr/bin/env python3
"""task LTC (19 Dec 2026): Lattice ('latt'), a surface of masses on springs (a skin, plate or string) with rattling collisions, as an
instrument and as a track effect, in the web engine and in 421Thalamus (native/engine/core/latt_core.h, native/instruments/latt.cpp,
native/engine/core/dev_latt.h). Puts the block (lat_presets.json as LATPRESETS + lat_core.js + lat_page.js) after
'/* ===== end task MLT ===== */' in index.html and lets the physical family's preset-row Preview play it. Idempotent: run it again on
a fresh index.html after a rebase.   python3 tools/edits/lat/lat_insert.py [index.html]"""
import json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
A, Z = '/* ===== task LTC: Lattice', '/* ===== end task LTC ===== */'
if A in s:
    a = s.index(A); z = s.index(Z) + len(Z) + 1; s = s[:a] + s[z:]
rd = lambda n: open(os.path.join(HERE, n), encoding='utf-8').read().strip() + '\n'
pre = json.dumps(json.load(open(os.path.join(HERE, 'lat_presets.json'), encoding='utf-8')), separators=(',', ':'), ensure_ascii=False)
block = (A + ' (latt), a grid of masses on springs (square, 2:1, round or one row; fixed, free or clamped) that a mallet, pluck,\n'
         '   bow or the track\'s sound sets ringing, with points that rattle against snare wires, a loose plate, a sitar bridge or a chain.\n'
         '   The core is native/engine/core/latt_core.h line for line (same samples in the web engine and 421Thalamus; check\n'
         '   tools/native-lab/lat_check.py, UI test tools/ui-tests/taskLTC.py, docs/lattice.md). Edit tools/edits/lat/ and re-run lat_insert.py.\n'
         '   Off switch for the web sound UI.latOn=false. ===== */\n'
         'const LATPRESETS=' + pre + ';\n' + rd('lat_core.js') + rd('lat_page.js') + Z + '\n')
anchor = '/* ===== end task MLT ===== */\n'
assert s.count(anchor) == 1, 'anchor'
s = s.replace(anchor, anchor + block)
EDITS = [("if(ty!=='rmat'&&ty!=='fila'&&ty!=='mlth')return;", "if(ty!=='rmat'&&ty!=='fila'&&ty!=='mlth'&&ty!=='latt')return;", 1)]
for old, new, n in EDITS:
    if new in s: continue
    if s.count(old) < n: raise SystemExit('anchor not found: ' + old[:70])
    s = s.replace(old, new, n)
open(P, 'w', encoding='utf-8').write(s)
print('task LTC block in', P, len(block), 'chars')
