#!/usr/bin/env python3
# for: task API-31
# Proxima Centauri ('acen'): the 12 mode ratios of the four crystals in native/instruments/acen.cpp (Cubic, Hex, Quasi,
# Harmonic) against tools/as-lab/reference.json 'exact' -> 'lattice_ratios' (the lab rounds to 4 decimals).
# acen_check.cpp hears only Cubic's first four modes; this reads every number. No build needed.
#   python3 tools/native-lab/as_lattice_check.py      (exit 1 on a mismatch)
import json, os, re, sys
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
src = open(os.path.join(ROOT, 'native', 'instruments', 'acen.cpp'), encoding='utf-8').read()
ref = json.load(open(os.path.join(ROOT, 'tools', 'as-lab', 'reference.json')))['exact']['lattice_ratios']
i = src.index('the 12 mode ratios of the four crystals')
body = src[src.index('{', src.index('\n', i)):]
rows, depth, cur = [], 0, ''
for ch in body:
    if ch == '{':
        depth += 1; cur = ''
        continue
    if ch == '}':
        depth -= 1
        if depth == 1: rows.append([float(x) for x in re.findall(r'[0-9.]+', cur)])
        if depth == 0: break
        continue
    cur += ch
bad = 0
for name, row in zip(['cubic', 'hex', 'quasi', 'harmonic'], rows + [None] * 4):
    want = ref[name]
    if row is None:
        print('FAIL %-8s missing in acen.cpp' % name); bad += 1; continue
    off = [k for k in range(12) if k >= len(row) or abs(row[k] - want[k]) > 6e-5]
    print('%s %-8s %d ratios%s' % ('ok  ' if not off and len(row) == 12 else 'FAIL', name, len(row), (' off at modes ' + str([k + 1 for k in off])) if off else ''))
    bad += bool(off) or len(row) != 12
print('as_lattice_check: %d of 4 crystals match the lab' % (4 - bad))
sys.exit(1 if bad else 0)
