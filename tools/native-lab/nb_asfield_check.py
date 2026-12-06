#!/usr/bin/env python3
# task NB (6 Dec, task API-2's 'NB needs'): Proxima Centauri's Field level against the lab (tools/native-lab/as_field_level.cpp:
# wet against dry at Space 10, 25, 50, 75, 100, within 2 dB of tools/as-lab/reference.json). Runs from the repository's root.
# Usage (ci_local's form): nb_asfield_check.py build/alengine build/albus OUTDIR (ci_local builds the target as_field_level)
import os, subprocess, sys
eng = sys.argv[1] if len(sys.argv) > 1 else 'build/alengine'
out = sys.argv[3] if len(sys.argv) > 3 else 'out-asfield'
os.makedirs(out, exist_ok=True)
root = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
exe = os.path.abspath(os.path.join(os.path.dirname(eng) or '.', 'instruments', 'as_field_level'))
if not os.path.exists(exe):
    print(f'FAIL as_field_level: {exe} is missing (build the target as_field_level)'); sys.exit(1)
p = subprocess.run([exe], capture_output=True, text=True, timeout=300, cwd=root)
txt = p.stdout + p.stderr
open(os.path.join(out, 'as_field_level.txt'), 'w').write(txt)
bad = [l for l in txt.splitlines() if l.startswith('FAIL') or ' FAIL ' in l]
for l in txt.splitlines():
    if 'field level' in l: print('     ' + l[:160])
if p.returncode != 0 or bad:
    print(f'FAIL as_field_level: exit {p.returncode}; ' + (bad[0][:200] if bad else (txt.strip().splitlines() or ['no output'])[-1][:200])); sys.exit(1)
print('nb_asfield_check: PASS')
