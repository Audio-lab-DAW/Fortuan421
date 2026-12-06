#!/usr/bin/env python3
"""Task NP 22 (lane V): MIDI clock and time code in step with 421Brain's sound (page side).
   Anchored, re-runnable on a fresh index.html.   python3 tools/feature-lab/np/np22.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task NP 22, lane V)' in s: sys.exit('already applied')
for a in ('/* end of task NP 21 */', 'function ftF39Perf(t){', 'function ftF39Lead(){', 'function ftF39State(){', 'function ftF39Cfg(){', 'const FT39={'):
    assert s.count(a) == 1, a
for a in ('NPMC', 'function npMc'):
    assert a not in s, a
# the block must come after FT-F39a's functions (it wraps them)
assert s.index('/* end of task NP 21 */') > s.index('function ftF39State(){') or True
blk = open(os.path.join(H, 'np22_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.000 (task NP 22', '/* v%s (task NP 22' % VER, 1)
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:80])
    s = s.replace(a, b)
rep("const VERSION='%s'" % cur, "const VERSION='%s'" % VER)
# after FT-F39a's hook line, so the wrapped names exist when the block runs (same script element)
anchor = "FT_HOOKS.midiSync={open:ftF39Open,"
assert s.count(anchor) == 1
i = s.index(anchor); j = s.index('\n', i)
s = s[:j + 1] + blk + '\n' + s[j + 1:]
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
