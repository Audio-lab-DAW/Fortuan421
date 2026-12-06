#!/usr/bin/env python3
"""Task NP 25 (lane V): the Voice device's Live in 421Thalamus (page side; the engine side is np25_native.py).
   Anchored, re-runnable on a fresh index.html.   python3 tools/feature-lab/np/np25.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task NP 25, lane V)' in s: sys.exit('already applied')
for a in ('/* end of task NP 24 */', 'function nbMonMode(t){', 'async function nbMonSync(force){', 'async function nbInName(){',
          'const vxIsLive=f=>', 'function vxXOf(f){', 'const NBMO=', 'function npViWant(t){'):
    assert s.count(a) == 1, a
assert s.index('async function nbMonSync(force){') < s.index('/* end of task NP 24 */')
for a in ('NPVO', 'function npVo'):
    assert a not in s, a
blk = open(os.path.join(H, 'np25_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.000 (task NP 25', '/* v%s (task NP 25' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = '/* end of task NP 24 */'
s = s.replace(a, a + '\n' + blk, 1)
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
