#!/usr/bin/env python3
"""Task NP 27 (lane V): a MIDI keyboard plays 421Thalamus's instrument (lane J's fast MIDI path steps aside for tracks the engine
   plays live notes for). Page only. Anchored, re-runnable on a fresh index.html.   python3 tools/feature-lab/np/np27.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task NP 27, lane V)' in s: sys.exit('already applied')
for a in ('/* end of task NP 26 */', 'function ltFastKind(x){', 'function ltFastEval(){', 'const ltFastSoon=()=>{',
          'const ltFastOK=()=>', 'function nbLiveOk(t){', 'function nbApi(){'):
    assert s.count(a) == 1, a
for a in ('NPLF', 'function npLf'):
    assert a not in s, a
blk = open(os.path.join(H, 'np27_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.000 (task NP 27', '/* v%s (task NP 27' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = '/* end of task NP 26 */'
s = s.replace(a, a + '\n' + blk, 1)
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
