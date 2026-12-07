#!/usr/bin/env python3
# task NB (7 Dec, alengine 1.21, perf row 34): the six effects whose tail used to keep them running for ever (blur, conv, crk, etape,
# reverb, vdelay) stop costing once their output has been under -140 dB for 3 s past their longest delay (tailSleepSec), and every
# other effect still passes API-39's idle-cost rule. Runs build/api_fx_idle_cost. Usage (ci_local's form): nb_tailsleep_check.py ENGINE ALBUS OUTDIR
import os, subprocess, sys
albus = sys.argv[2] if len(sys.argv) > 2 else 'build/albus'
out = sys.argv[3] if len(sys.argv) > 3 else 'out-tailsleep'
os.makedirs(out, exist_ok=True)
tool = os.path.join(os.path.dirname(os.path.abspath(albus)), 'api_fx_idle_cost')
six = ['blur', 'conv', 'crk', 'etape', 'reverb', 'vdelay']
p = subprocess.run([tool] + six, capture_output=True, text=True, timeout=600)
txt = p.stdout + p.stderr
open(os.path.join(out, 'api_fx_idle_cost.txt'), 'w').write(txt)
bad = [l for l in txt.splitlines() if l.split()[:1] and l.split()[0] in ('FAIL', 'known')]
oks = [l.split()[1] for l in txt.splitlines() if l.startswith('ok ')]
if p.returncode != 0 or bad or sorted(oks) != six:
    print('FAIL nb_tailsleep_check: %s' % ((bad or txt.strip().splitlines() or ['no output'])[0][:200])); sys.exit(1)
print('nb_tailsleep_check: PASS the six tails sleep (%s)' % '; '.join(l.split()[1] + ' idle ' + l.split()[7] + ' %' for l in txt.splitlines() if l.startswith('ok ')))
