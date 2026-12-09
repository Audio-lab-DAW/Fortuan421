#!/usr/bin/env python3
# task NB (9 Dec, alengine 1.36, task GEM's Vocoder notes): runs build/alvoccheck: the Chord menu (chordName) decides the
# carrier's notes in 421Thalamus, the band levels reach the display ("dr", one number per band), a wider Band width widens the
# bands, a single note is not detuned.
# Usage (ci_local's form): nb_voc_check.py ENGINE ALBUS OUTDIR
import os, subprocess, sys
albus = sys.argv[2] if len(sys.argv) > 2 else 'build/albus'
exe = os.path.join(os.path.dirname(os.path.abspath(albus)), 'alvoccheck')
r = subprocess.run([exe], capture_output=True, text=True)
print(r.stdout.rstrip())
if r.returncode: print(r.stderr[-400:])
ok = r.returncode == 0 and 'voc_check: PASS' in r.stdout
print(('ok   ' if ok else 'FAIL ') + 'alvoccheck (the Vocoder in 421Thalamus)')
sys.exit(0 if ok else 1)
