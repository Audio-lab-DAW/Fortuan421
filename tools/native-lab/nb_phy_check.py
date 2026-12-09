#!/usr/bin/env python3
# task NB (9 Dec, task PHY2's NB needs): the physical family's checks against PHY1's numbers (phy_check: Prism, the kit,
# Resonant Matter); inst_check rmat is printed for information only (9 Dec: its default-patch sweep finds Bow's and Effect
# mode's knobs idle, as they are by design, and a 1.7 dB peak: PHY2's to look at). Usage (ci_local's form): nb_phy_check.py build/alengine build/albus OUTDIR
# (the checks sit in build/instruments/; ci_local builds them when its target list has phy_check)
import os, subprocess, sys
eng = sys.argv[1] if len(sys.argv) > 1 else 'build/alengine'
out = sys.argv[3] if len(sys.argv) > 3 else 'out-phy'
os.makedirs(out, exist_ok=True)
bdir = os.path.join(os.path.dirname(eng) or '.', 'instruments')
fails = 0
for name, args in (('phy_check', []), ('inst_check', ['rmat'])):
    exe = os.path.join(bdir, name)
    if not os.path.exists(exe):
        print(f'FAIL {name}: {exe} is missing (build the target {name})'); fails += 1; continue
    p = subprocess.run([exe] + args, capture_output=True, text=True, timeout=600)
    txt = p.stdout + p.stderr
    open(os.path.join(out, name + '.txt'), 'w').write(txt)
    bad = [l for l in txt.splitlines() if l.startswith('FAIL') or ' FAIL ' in l]
    if name == 'inst_check':   # information only (see the top)
        print(f'info {name} {" ".join(args)}: ' + (bad[0][:200] if bad else txt.strip().splitlines()[0][:200])); continue
    if p.returncode != 0 or bad:
        print(f'FAIL {name} {" ".join(args)}: exit {p.returncode}; ' + (bad[0][:200] if bad else txt.strip().splitlines()[-1][:200]))
        fails += 1
    else:
        print(f'ok   {name} {" ".join(args)}: {txt.strip().splitlines()[-1][:120]}')
print('nb_phy_check: ' + ('PASS' if not fails else f'FAIL {fails}'))
sys.exit(1 if fails else 0)
