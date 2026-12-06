# Task QS2 T7 (docs/quasar-dsp.md 18.5): Quasar against QS1's reference numbers, tools/qs-lab/reference.json 'checks'.
# Plays the 36 settings of QS1's run4_measure.py through the CURRENT native/instruments/quasar.cpp (tools/qs-lab/qsengine.py
# builds it into QS_BUILD, a scratch folder; nothing is written into the repository) and compares what it plays with the
# file's 'expect' within the file's 'tol'. reference.json is only read.
# Use: python3 native/instruments/tests/quasar_ref.py        (about 1 to 2 minutes; prints one line per check, then 'quasar_ref: PASS n/n')
import json, os, sys, tempfile, types

HERE = os.path.dirname(os.path.abspath(__file__)); LAB = os.path.normpath(os.path.join(HERE, '..', '..', '..', 'tools', 'qs-lab'))
os.environ.setdefault('QS_BUILD', os.path.join(tempfile.gettempdir(), 'qs2-ref-build'))
sys.path.insert(0, LAB)
import run4_measure as M  # noqa: E402

ref = json.load(open(os.path.join(LAB, 'reference.json')))
want = {c['id']: c for c in ref['checks']}
got = {}
# run4_measure.main() measures and writes reference.json at its end: keep its numbers, write nothing, skip section 14's lab work
M.json = types.SimpleNamespace(load=json.load, dump=lambda obj, f, **k: got.update({c['id']: c for c in obj['checks']}))
M.C.measure = lambda: {}
_open = open
M.open = lambda p, m='r', *a, **k: (_open(os.devnull, m) if 'w' in m else _open(p, m, *a, **k))
M.main()

bad = []
for cid, c in want.items():
    g = got.get(cid)
    if g is None:
        bad.append(cid); print('MISS %-22s not measured' % cid); continue
    ok = abs(g['engine'] - c['expect']) <= c['tol']
    if not ok: bad.append(cid)
    print('%-4s %-22s expect %10.3f  engine %10.3f  (when the file was made %10.3f)  tol %g %s' % ('ok' if ok else 'FAIL', cid, c['expect'], g['engine'], c['engine'], c['tol'], c['unit']))
n = len(want)
print('quasar_ref: %s %d/%d%s' % ('PASS' if not bad else 'FAIL', n - len(bad), n, (': ' + ' '.join(bad)) if bad else ''))
sys.exit(1 if bad else 0)
