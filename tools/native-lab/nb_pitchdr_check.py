#!/usr/bin/env python3
# task NB (9 Dec, alengine 1.35, task GEM's Pitch & Formant / Pitch Correction notes): runs build/alstftcheck, the spectral
# effects' check (Resonance Suppressor, Pitch Shifter, Pitch Correction), which now also checks their display report
# ("dr": f0, target note, ratio; one report every 3 hops; silence = no pitch).
# Usage (ci_local's form): nb_pitchdr_check.py ENGINE ALBUS OUTDIR
import os, subprocess, sys
albus = sys.argv[2] if len(sys.argv) > 2 else 'build/albus'
exe = os.path.join(os.path.dirname(os.path.abspath(albus)), 'alstftcheck')
r = subprocess.run([exe], capture_output=True, text=True)
for l in r.stdout.splitlines():
    if l.startswith('FAIL') or ' dr:' in l or l.startswith('stft_check'): print(l)
ok = r.returncode == 0 and 'stft_check: PASS' in r.stdout
print(('ok   ' if ok else 'FAIL ') + 'alstftcheck (with the pitch devices\' display report)')
sys.exit(0 if ok else 1)
