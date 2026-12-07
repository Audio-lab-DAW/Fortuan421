#!/usr/bin/env python3
# for: task API-41
# Quasar's note start through the hole (docs/quasar-dsp.md 15, reference.json 'attack_ring_alone_peak_db'): the only part of
# tools/qs-lab/reference.json no check read. The Ring alone (Binary off, Mass 0 and 60) on A1, A3, A5, played by the CURRENT
# native/instruments/quasar.cpp (tools/qs-lab/qsengine.py builds it into QS_BUILD, a scratch folder), against:
#   - the lab's law (qscore's Ring voice): the engine at Mass 0 within LAW_DB below it and never more than 1 dB over it;
#   - the numbers of run 4, before the dsp 15 fix (the hole opened slowly, 2 ms fade): every row at least GAIN_DB louder,
#     so the fix cannot quietly come undone.
# Use: QS_BUILD=/tmp/qsb python3 tools/native-lab/api_qs_attack.py   (x86 runner: configure QS_BUILD/bi first with
#   cmake -S native/instruments -B $QS_BUILD/bi -DCMAKE_CXX_FLAGS=-mno-sse4.2). About 20 s once built.
import json, os, sys
import numpy as np
LAB = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'qs-lab'))
sys.path.insert(0, LAB)
import qsengine as En, qscore as Q  # noqa: E402

LAW_DB, GAIN_DB, T0 = 6.0, 1.5, 0.05   # A1 at Mass 0 gained only 2.0 dB (a 55 Hz ring lasts long enough)
old = json.load(open(os.path.join(LAB, 'reference.json')))['attack_ring_alone_peak_db']
db = lambda y: round(20 * np.log10(max(np.max(np.abs(y)), 1e-12)), 1)
fails = 0
def ok(c, m):
    global fails
    print(('ok   ' if c else 'FAIL ') + m); fails += 0 if c else 1
for name, key in (('A1', 33), ('A3', 57), ('A5', 81)):
    law = db(Q.voice(En.hz(key), dict(rng=0), fate='Ring'))
    eng = {}
    for mass in (0, 60):
        y = En.render(dict(bin=-90, rng=0, mass=mass), [(T0, 0, key)], 0.6)
        ok(bool(np.all(np.isfinite(y))), f'{name} Mass {mass}: finite')
        eng[mass] = db(y); was = old[f'{name} mass {mass}']
        ok(eng[mass] >= was + GAIN_DB, f'{name} Mass {mass}: {eng[mass]:+.1f} dB, run 4 (before dsp 15) {was:+.1f}: at least {GAIN_DB:g} dB louder')
        ok(eng[mass] <= law + 1.0, f'{name} Mass {mass}: not over the lab law {law:+.1f} dB by more than 1 dB')
    ok(eng[0] >= law - LAW_DB, f'{name} Mass 0: {eng[0]:+.1f} dB within {LAW_DB:g} dB of the lab law {law:+.1f}')
    ok(eng[60] <= eng[0] + 0.5, f'{name}: Mass 60 ({eng[60]:+.1f}) not louder than Mass 0 ({eng[0]:+.1f})')
print('api_qs_attack: ' + ('PASS' if not fails else f'FAIL {fails}'))
sys.exit(1 if fails else 0)
