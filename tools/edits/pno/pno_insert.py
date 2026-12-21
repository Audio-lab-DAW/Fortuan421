#!/usr/bin/env python3
"""task PNO (21 Dec 2026): the Piano ('pno'), a modelled acoustic piano that plays in 421Thalamus (native/instruments/piano.cpp; no web
sound: the web UI is being replaced by the native app). Puts the block (pno_presets.json as PNOPRESETS + pno_page.js) after
'/* ===== end task TPG ===== */' in index.html and lets the physical family's preset-row Preview play it. Idempotent: run it again on a
fresh index.html after a rebase.   python3 tools/edits/pno/pno_insert.py [index.html]"""
import json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
A, Z = '/* ===== task PNO: Piano', '/* ===== end task PNO ===== */'
if A in s:
    a = s.index(A); z = s.index(Z) + len(Z) + 1; s = s[:a] + s[z:]
rd = lambda n: open(os.path.join(HERE, n), encoding='utf-8').read().strip() + '\n'
pre = json.dumps(json.load(open(os.path.join(HERE, 'pno_presets.json'), encoding='utf-8')), separators=(',', ':'), ensure_ascii=False)
block = (A + ' (pno), a modelled acoustic piano: felt hammers on 1-3 stiff, detuned strings per key, two-stage decay, dampers, sustain\n'
         '   and soft pedal, sympathetic resonance, soundboard and room, and its own Hammer, Key, Damper and Pedal noise levels. The sound is\n'
         '   421Thalamus\'s only (native/instruments/piano.cpp; docs/piano.md; checks inst_check pno and tools/native-lab/pno_analyse.py).\n'
         '   Edit tools/edits/pno/ and re-run pno_insert.py. ===== */\n'
         'const PNOPRESETS=' + pre + ';\n' + rd('pno_page.js') + Z + '\n')
anchor = '/* ===== end task TPG ===== */\n'
assert s.count(anchor) == 1, 'anchor'
s = s.replace(anchor, anchor + block)
old = "if(ty!=='rmat'&&ty!=='fila'&&ty!=='mlth'&&ty!=='latt')return;"
new = "if(ty!=='rmat'&&ty!=='fila'&&ty!=='mlth'&&ty!=='latt'&&ty!=='pno')return;"
if new not in s:
    if old not in s:
        raise SystemExit('anchor not found: preview')
    s = s.replace(old, new, 1)
open(P, 'w', encoding='utf-8').write(s)
print('task PNO block in', P, len(block), 'chars')
