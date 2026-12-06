#!/usr/bin/env python3
# task NB 0.84 (BH2 E3's 'NB needs': Black Hole's Hawking 'hout'): runs build/alauxcheck (native/tests/aux_check.cpp): a device's
# second output taken by another track (scene "inputs": {"from": track, "dev": fx id}).
# Usage (ci_local's form): nb_aux_check.py build/alengine build/albus OUTDIR
import os, subprocess, sys
eng = sys.argv[1] if len(sys.argv) > 1 else 'build/alengine'
out = sys.argv[3] if len(sys.argv) > 3 else 'out-aux'
os.makedirs(out, exist_ok=True)
exe = os.path.join(os.path.dirname(eng) or '.', 'alauxcheck')
if not os.path.exists(exe):
    print(f'FAIL alauxcheck: {exe} is missing (ci_local builds it)'); sys.exit(1)
p = subprocess.run([exe], capture_output=True, text=True, timeout=300)
txt = p.stdout + p.stderr
open(os.path.join(out, 'aux_check.txt'), 'w').write(txt)
print(txt.strip())
bad = [l for l in txt.splitlines() if l.startswith('FAIL')]
print('nb_aux_check: ' + ('PASS' if p.returncode == 0 and not bad else 'FAIL'))
sys.exit(0 if p.returncode == 0 and not bad else 1)
