#!/usr/bin/env python3
"""task BH4 P5: presets (docs/black-hole-presets.json), Key track, Hawking to, dshow; BH1 run 5's defaults in the P1 block.
Re-runnable: replaces an existing P5 block right after the P4 block; the defaults swap is skipped when already done.
   python3 tools/feature-lab/bh4/p5.py [index.html] [version]"""
import sys, os, re, json
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
s = open(F, encoding='utf-8').read()
assert '/* ===== end task BH4 P4 ===== */' in s, 'P4 must be in'
# BH1 run 5's defaults (dsp 5.1): Redshift 12, Bend 1.0, Fade 13.6 dB
for a, b in [("shift:[0,36,7,'bh:st'],bend:[.25,4,1.5,'rx',1]", "shift:[0,36,12,'bh:st'],bend:[.25,4,1,'rx',1]"), ("pfade:[3,30,12,'dB']", "pfade:[3,30,13.6,'dB']")]:
    if b in s: continue
    assert s.count(a) == 1, 'anchor: ' + a
    s = s.replace(a, b)
D = json.load(open(os.path.join(ROOT, 'docs', 'black-hole-presets.json'), encoding='utf-8'))
SW = {'blue', 'hout', 'shold', 'smute'}
def fix(p):
    o = {}
    for k, v in p.items():
        if k == 'b': o['b'] = fix(v or {})
        elif k in SW: o[k] = bool(v)
        else: o[k] = v
    return o
pre = []
for r in D['presets']:
    slug = re.sub(r'[^a-z0-9]+', '_', r['name'].lower()).strip('_')
    pre.append({'slug': slug, 'name': r['name'], 'use': r.get('use', ''), 'words': r.get('words', ''), 'p': fix(r['p'])})
assert len({x['slug'] for x in pre}) == len(pre)
js = json.dumps(pre, ensure_ascii=False, separators=(',', ':'))
assert '</script' not in js
blk = open(os.path.join(HERE, 'p5_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
blk = blk.replace('@@BHPRE@@', js)
A0, A1 = "/* ===== task BH4 P5:", "/* ===== end task BH4 P5 ===== */\n"
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* ===== end task BH4 P4 ===== */\n"
assert s.count(anchor) == 1
assert 'function bhPickSrc' not in s and 'function bhArrange' in s and 'function nbFxP' in s and 'function nbScene' in s
s = s.replace(anchor, anchor + blk)
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('BH4 P5 in', F, 'presets', len(pre), 'version', VER or '(unchanged)')
