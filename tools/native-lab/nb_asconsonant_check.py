#!/usr/bin/env python3
# task NB (7 Dec, task API's offer): Proxima Centauri's consonants against the lab (tools/native-lab/as_consonant_check.cpp:
# s t k p z sh before 'a' at Language 0 and 100, every row within 5 dB of tools/as-lab/reference.json, Language moves them the lab's way).
# Usage (ci_local's form): nb_asconsonant_check.py build/alengine build/albus OUTDIR (ci_local builds the target as_consonant_check)
import os, subprocess, sys
eng = sys.argv[1] if len(sys.argv) > 1 else 'build/alengine'
out = sys.argv[3] if len(sys.argv) > 3 else 'out-asconsonant'
os.makedirs(out, exist_ok=True)
root = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
exe = os.path.abspath(os.path.join(os.path.dirname(eng) or '.', 'instruments', 'as_consonant_check'))
if not os.path.exists(exe):
    print(f'FAIL as_consonant_check: {exe} is missing (build the target as_consonant_check)'); sys.exit(1)
p = subprocess.run([exe], capture_output=True, text=True, timeout=300, cwd=root)
txt = p.stdout + p.stderr
open(os.path.join(out, 'as_consonant_check.txt'), 'w').write(txt)
bad = [l for l in txt.splitlines() if l.startswith('FAIL') or ' FAIL ' in l]
for l in txt.splitlines():
    if l.startswith(('PASS','as_consonant','  ')) or 'within' in l: print('     ' + l[:160])
if p.returncode != 0 or bad:
    print(f'FAIL as_consonant_check: exit {p.returncode}; ' + (bad[0][:200] if bad else (txt.strip().splitlines() or ['no output'])[-1][:200])); sys.exit(1)
print('nb_asconsonant_check: PASS')
