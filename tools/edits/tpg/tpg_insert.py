#!/usr/bin/env python3
"""task TPG (19 Dec 2026): Topograph ('topo'), wave terrain + scanned synthesis (an orbit flies over a landscape that ripples like
water) that plays in the web engine and in 421Thalamus (native/instruments/topo.cpp). Puts the block (tpg_presets.json as TPGPRESETS
+ tpg_core.js + tpg_page.js) after '/* ===== end task MLT ===== */' in index.html. Idempotent: run it again on a fresh index.html
after a rebase.   python3 tools/edits/tpg/tpg_insert.py [index.html]"""
import json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
A, Z = '/* ===== task TPG: Topograph', '/* ===== end task TPG ===== */'
if A in s:
    a = s.index(A); z = s.index(Z) + len(Z) + 1; s = s[:a] + s[z:]
rd = lambda n: open(os.path.join(HERE, n), encoding='utf-8').read().strip() + '\n'
pre = json.dumps(json.load(open(os.path.join(HERE, 'tpg_presets.json'), encoding='utf-8')), separators=(',', ':'), ensure_ascii=False)
block = (A + ' (topo), wave terrain + scanned synthesis: an orbit flies over two morphed landscapes at the note\'s\n'
         '   frequency, the height under it is the sound, and the ground ripples like water (push, press, rain). The core is\n'
         '   native/instruments/topo.cpp line for line (same samples in the web engine and 421Thalamus; check tools/native-lab/tpg_check.py,\n'
         '   UI test tools/ui-tests/taskTPG.py). Edit tools/edits/tpg/ and re-run tpg_insert.py. Off switch for the web sound UI.tpgOn=false. ===== */\n'
         'const TPGPRESETS=' + pre + ';\n' + rd('tpg_core.js') + rd('tpg_page.js') + Z + '\n')
anchor = '/* ===== end task MLT ===== */\n'
assert s.count(anchor) == 1, 'anchor'
s = s.replace(anchor, anchor + block)
open(P, 'w', encoding='utf-8').write(s)
print('task TPG block in', P, len(block), 'chars')
