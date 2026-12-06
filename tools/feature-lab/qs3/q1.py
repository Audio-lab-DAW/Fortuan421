#!/usr/bin/env python3
"""task QS3 Q1: puts the Quasar block (q1_block.js) into index.html right after the Black Hole's page block (lane BH4) and before
task NB's analysis devices note (it reads BH4.p, BH4.lab, BH4.init and NB's NBA_INST). Re-runnable: an existing 'task QS3 Q1'
block is replaced. Bumps VERSION when given one.
   python3 tools/feature-lab/qs3/q1.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
blk = open(os.path.join(HERE, 'q1_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
# QS1's presets (docs/quasar-presets.json) into the block: slug -> {n, g, t, p, b}; JD = the values they were measured on
import json
J = json.load(open(os.path.join(HERE, '..', '..', '..', 'docs', 'quasar-presets.json'), encoding='utf-8'))
GN = {'real numbers': 'Real numbers', 'kick': 'Kicks', 'stab': 'Stabs', 'pluck': 'Plucks', 'bell': 'Bells', 'drone': 'Drones',
      'pad': 'Pads', 'riser': 'Risers', 'impact': 'Impacts', 'strange effect': 'Strange effects'}
D = {k: v for k, v in J['defaults'].items() if k != 'b'}
P = {}
for r in J['presets']:
    slug = re.sub(r'[^a-z0-9]', '', r['name'].lower())[:14]
    assert slug not in P and slug != 'init', slug
    for k in list(r['p']) + list(r.get('b', {})):
        assert k in D, (r['name'], k)
    P[slug] = {'n': r['name'], 'g': GN.get(r['kind'], r['kind'].capitalize()), 't': (r['words'] + ' ' + r.get('play', '')).strip(),
               'p': r['p'], 'b': r.get('b', {})}
assert len(P) == len(J['presets'])
js = lambda o: json.dumps(o, ensure_ascii=False, separators=(',', ':'))
assert blk.count('@@QSPRE@@') == 1 and blk.count('@@QSJD@@') == 1
blk = blk.replace('@@QSPRE@@', js(P)).replace('@@QSJD@@', js(D))
A0, A1 = "/* ===== task QS3 Q1:", "/* ===== end task QS3 Q1 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* task NB FX run 47: the analysis devices in 421Brain"
assert s.count(anchor) == 1, 'anchor: task NB FX run 47 note'
k = s.index(anchor)
assert s.find("const BH4=") != -1 and s.find("const BH4=") < k, 'the Black Hole page block (BH4) comes before the anchor'
assert s.find("const NBA_INST=") != -1 and s.find("const NBA_INST=") < k, 'NBA_INST comes before the anchor'
assert "PRESETS.quasar" not in s, 'no other Quasar'
s = s[:k] + blk + s[k:]
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('QS3 Q1 in', F, 'version', VER or '(unchanged)')
