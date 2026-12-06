#!/usr/bin/env python3
"""Task NP 24 (lane V): MIDI clock and time code out let the web engine rest while 421Thalamus plays (page side only).
   Anchored, re-runnable on a fresh index.html.   python3 tools/feature-lab/np/np24.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task NP 24, lane V)' in s: sys.exit('already applied')
for a in ('/* end of task NP 22 */', 'function pwcWhy(){', 'function ftF39Run(){', 'function ftF39OutOn(){', 'const PWZ={', 'function npMcOn(){'):
    assert s.count(a) == 1, a
assert s.index('function pwcWhy(){') < s.index('/* end of task NP 22 */')
for a in ('NPMR', 'function npMr'):
    assert a not in s, a
blk = open(os.path.join(H, 'np24_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.000 (task NP 24', '/* v%s (task NP 24' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = '/* end of task NP 22 */'
s = s.replace(a, a + '\n' + blk, 1)
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
