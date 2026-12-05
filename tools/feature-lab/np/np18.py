#!/usr/bin/env python3
"""Task NP 18 (lane V): the safety limiter's ceiling in 421Brain (page side). Anchored, re-runnable on a fresh index.html.
   python3 tools/feature-lab/np/np18.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task NP 18, lane V)' in s: sys.exit('already applied')
for a in ('/* end of task NP 15b */', 'function npLsWant(){', 'function limSet(db){'):
    assert s.count(a) == 1, a
for a in ('NPCL', 'function npCl'):
    assert a not in s, a
blk = open(os.path.join(H, 'np18_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.000 (task NP 18', '/* v%s (task NP 18' % VER, 1)
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:80])
    s = s.replace(a, b)
rep("const VERSION='%s'" % cur, "const VERSION='%s'" % VER)
rep('/* end of task NP 15b */\n', '/* end of task NP 15b */\n' + blk + '\n')
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
