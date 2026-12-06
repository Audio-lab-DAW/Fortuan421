#!/usr/bin/env python3
# task AS3: Proxima Centauri's ('acen') own checks (native/instruments/tests/acen_check.cpp: the seeded pattern, Pulse hits
# bit-identical and exactly Length long, the Reactor's knobs, mono and glide, clicks, block sizes, rates, extremes, CPU)
# and inst_check acen. Usage (ci_local's form): as3_acen_check.py build/alengine build/albus OUTDIR
# (the checks sit in build/instruments/; ci_local builds them when its target list has acen_check)
import os, subprocess, sys
eng = sys.argv[1] if len(sys.argv) > 1 else 'build/alengine'
out = sys.argv[3] if len(sys.argv) > 3 else 'out-acen'
os.makedirs(out, exist_ok=True)
bdir = os.path.join(os.path.dirname(eng) or '.', 'instruments')
fails = 0
for name, args in (('acen_check', []), ('inst_check', ['acen'])):
    exe = os.path.join(bdir, name)
    if not os.path.exists(exe):
        print(f'FAIL {name}: {exe} is missing (build the target {name})'); fails += 1; continue
    p = subprocess.run([exe] + args, capture_output=True, text=True, timeout=600)
    txt = p.stdout + p.stderr
    open(os.path.join(out, name + '.txt'), 'w').write(txt)
    bad = [l for l in txt.splitlines() if l.startswith('FAIL') or ' FAIL ' in l]
    if p.returncode != 0 or bad:
        print(f'FAIL {name} {" ".join(args)}: exit {p.returncode}; ' + (bad[0][:200] if bad else txt.strip().splitlines()[-1][:200]))
        fails += 1
    else:
        print(f'ok   {name} {" ".join(args)}: {txt.strip().splitlines()[-1][:120]}')
print('as3_acen_check: ' + ('PASS' if not fails else f'FAIL {fails}'))
sys.exit(1 if fails else 0)
