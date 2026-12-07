#!/usr/bin/env python3
# task NB (7 Dec, alengine 1.18): every knob index.html's FXDEF gives an effect (native/engine/core/fx_defaults.h, generated) must be
# read by the 421Thalamus device registered for that type, by its own name. Found the Bitcrusher's Anti-alias ("aa": the page's
# worklet renamed it to pre, 421Thalamus read only "pre"). A knob built from parts in C++ (l1..l8, t1..t3) is matched by its prefix.
# MIDI devices (played by the page) and meter taps (display settings only) are listed in PAGE_ONLY.
# Usage (ci_local's form): nb_knob_census_check.py ENGINE ALBUS OUTDIR
import glob, os, re, sys
root = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
out = sys.argv[3] if len(sys.argv) > 3 else 'out-knobcensus'
os.makedirs(out, exist_ok=True)
PAGE_ONLY = {'arp', 'bnotes', 'mutil', 'chord',                      # MIDI devices: the page plays their notes
             'ftrack',                                              # the Rack: the page's scene splits it into nodes (FT-F33a)
             'loud', 'measure', 'spec', 'tuner'}                    # meter taps: their knobs only change the display
src = {}
for f in glob.glob(os.path.join(root, 'native', '**', '*.h'), recursive=True) + glob.glob(os.path.join(root, 'native', '**', '*.cpp'), recursive=True):
    if '/third_party/' in f: continue
    src[f] = open(f, errors='ignore').read()
reg = {}
for f, t in src.items():
    for m in re.finditer(r'deviceRegistry\(\)\["(\w+)"\]\s*=\s*mk<([\w:]+)>', t): reg[m.group(1)] = m.group(2)
def files_of(q):
    ns, cls = q.split('::')[-2:] if '::' in q else (None, q)
    return [f for f, t in src.items() if re.search(r'(struct|class)\s+%s\b[^;]*\{' % cls, t) and (ns is None or re.search(r'namespace\s+%s\b' % ns, t))]
defs = {}
for m in re.finditer(r'\{"(\w+)", "(\w+)", ([^}]+)\}', src[os.path.join(root, 'native/engine/core/fx_defaults.h')]):
    defs.setdefault(m.group(1), []).append(m.group(2))
bad, n = [], 0
for typ, keys in defs.items():
    if typ in PAGE_ONLY: continue
    if typ not in reg: bad.append('%s: no 421Thalamus device registered' % typ); continue
    fs = files_of(reg[typ])
    text = ''.join(src[f] for f in fs)
    for k in keys:
        n += 1
        if '"%s"' % k in text: continue
        pre = re.match(r'([a-z]+)\d+$', k)
        if pre and re.search(r"'%s'|\"%s\"" % (pre.group(1), pre.group(1)), text): continue   # built from parts ('l' + digit)
        bad.append('%s.%s (%s in %s)' % (typ, k, reg[typ], ', '.join(os.path.relpath(f, root) for f in fs) or '?'))
open(os.path.join(out, 'census.txt'), 'w').write('\n'.join(bad) + '\n')
if bad:
    for b in bad: print('FAIL knob not read by 421Thalamus: ' + b)
    sys.exit(1)
print('nb_knob_census_check: PASS %d knobs of %d effect types read by 421Thalamus (%d page-only types skipped)' % (n, len(defs) - len(PAGE_ONLY & set(defs)), len(PAGE_ONLY & set(defs))))
