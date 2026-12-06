#!/usr/bin/env python3
# task NB (6 Dec, QS2's 'NB needs'): Quasar's own checks (native/instruments/tests/quasar_check.cpp: chirp, spin, clicks,
# Fates, Drone, Disk, rates) and inst_check on the two instruments that share wt_tables.h (quasar, wtab), in ci_local.sh.
# Usage (ci_local's form): nb_quasar_check.py build/alengine build/albus OUTDIR   (the checks sit in build/instruments/)
import os, subprocess, sys
eng = sys.argv[1] if len(sys.argv) > 1 else 'build/alengine'
out = sys.argv[3] if len(sys.argv) > 3 else 'out-quasar'
os.makedirs(out, exist_ok=True)
bdir = os.path.join(os.path.dirname(eng) or '.', 'instruments')
fails = 0
for name, args in (('quasar_check', []), ('inst_check', ['quasar', 'wtab'])):
    exe = os.path.join(bdir, name)
    if not os.path.exists(exe):
        print(f'FAIL {name}: {exe} is missing (ci_local builds it)'); fails += 1; continue
    p = subprocess.run([exe] + args, capture_output=True, text=True, timeout=600)
    txt = p.stdout + p.stderr
    open(os.path.join(out, name + '.txt'), 'w').write(txt)
    bad = [l for l in txt.splitlines() if l.startswith('FAIL') or ' FAIL ' in l]
    if p.returncode != 0 or bad:
        print(f'FAIL {name} {" ".join(args)}: exit {p.returncode}; ' + (bad[0][:200] if bad else txt.strip().splitlines()[-1][:200]))
        fails += 1
    else:
        print(f'ok   {name} {" ".join(args)}: {txt.strip().splitlines()[-1][:120]}')
print('nb_quasar_check: ' + ('PASS' if not fails else f'FAIL {fails}'))
sys.exit(1 if fails else 0)
