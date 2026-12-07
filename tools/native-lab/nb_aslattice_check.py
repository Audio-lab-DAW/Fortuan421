#!/usr/bin/env python3
# task NB (7 Dec, task API-31's offer): Proxima Centauri's 12 crystal mode ratios (Cubic, Hex, Quasi, Harmonic) in acen.cpp against
# the lab's exact numbers (tools/native-lab/as_lattice_check.py, no build). Usage (ci_local's form): nb_aslattice_check.py ENGINE ALBUS OUTDIR
import os, subprocess, sys
out = sys.argv[3] if len(sys.argv) > 3 else 'out-aslattice'
os.makedirs(out, exist_ok=True)
here = os.path.dirname(os.path.abspath(__file__))
p = subprocess.run([sys.executable, os.path.join(here, 'as_lattice_check.py')], capture_output=True, text=True, timeout=120)
txt = p.stdout + p.stderr
open(os.path.join(out, 'as_lattice_check.txt'), 'w').write(txt)
if p.returncode != 0:
    print('FAIL as_lattice_check: exit %d; %s' % (p.returncode, (txt.strip().splitlines() or ['no output'])[-1][:200])); sys.exit(1)
print('nb_aslattice_check: PASS ' + (txt.strip().splitlines() or [''])[-1][:120])
