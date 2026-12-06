#!/usr/bin/env python3
"""task AS4 C4: puts Proxima Centauri's presets (lane AS1's docs/alpha-centauri-presets.json, read here and built in), the isotopes
Core, Hollow, Prime and Shard first, the Wave notes, a sample drop on the plain panel, the Preview key and Render into index.html right
after the 'task AS4 C3' block (run c1.py to c3.py first). Re-runnable: an existing 'task AS4 C4' block is replaced. Bumps VERSION when
given one.
   python3 tools/feature-lab/as4/c4.py [index.html] [version]"""
import sys, os, re, json
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
s = open(F, encoding='utf-8').read()
J = json.load(open(os.path.join(ROOT, 'docs', 'alpha-centauri-presets.json'), encoding='utf-8'))
assert J.get('instrument') == 'acen' and len(J['presets']) >= 1, 'presets json'
J = {'defaults': J['defaults'], 'presets': [{k: p.get(k) for k in ('name', 'group', 'about', 'play', 'set')} for p in J['presets']]}
# lane AS3 R4b: 421Thalamus keeps 6 dB of headroom after Level, so AS1's presets play 6 dB under the lab. Until AS1 raises the Levels in the
# json itself, they are raised here (set LIFT to 0 once AS1 has done it). Level's range is -24 to 12 dB; State B's Level is raised too.
LIFT = 6.0
def _lift(d):
    if isinstance(d, dict) and isinstance(d.get('level'), (int, float)): d['level'] = max(-24.0, min(12.0, d['level'] + LIFT))
for _p in J['presets']:
    _s = _p['set'] = dict(_p.get('set') or {})
    if 'level' not in _s: _s['level'] = J['defaults'].get('level', -6)
    _lift(_s)
    if isinstance(_s.get('b'), dict) and _s['b']: _s['b'] = dict(_s['b']); _lift(_s['b'])
J['lift'] = LIFT
js = json.dumps(J, ensure_ascii=False, separators=(',', ':')).replace('</', '<\\/')
body = open(os.path.join(HERE, 'c4_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
assert body.count('__AS4J__') == 1
body = body.replace('__AS4J__', js)
A0, A1 = "/* ===== task AS4 C4:", "/* ===== end task AS4 C4 ===== */\n"
head = ("/* ===== task AS4 C4: Proxima Centauri's presets (lane AS1's docs/alpha-centauri-presets.json, built in by tools/feature-lab/as4/c4.py),\n"
        "   its own isotopes first, the Wave notes, a sample dropped on the plain panel, the Preview key and Render (421Thalamus renders the\n"
        "   test note onto a new audio track, as the Kick designer's Render). ===== */\n")
if A0 in s:
    i = s.index(A0); j = s.index(A1, i) + len(A1); s = s[:i] + s[j:]
anchor = "/* ===== end task AS4 C3 ===== */\n"
assert s.count(anchor) == 1, 'anchor: the end of task AS4 C3'
k = s.index(anchor) + len(anchor)
s = s[:k] + head + body + A1 + s[k:]
if VER:
    s, n = re.subn(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % VER, s, count=1); assert n == 1
open(F, 'w', encoding='utf-8').write(s)
print('AS4 C4 in', F, 'version', VER or '(unchanged)')
