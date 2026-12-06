#!/usr/bin/env python3
"""Task NP 23 (lane V): live MPE in 421Thalamus (page side). Anchored, re-runnable on a fresh index.html.
   python3 tools/feature-lab/np/np23.py [index.html] [version]   (engine and shell: np23_native.py)"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task NP 23, lane V)' in s: sys.exit('already applied')
for a in ('/* end of task NP 21 */', 'function ftmpSet(on,auto){', 'function ftmpPitch(L,st){', 'function ftmpPress(L,q){', 'function nbLiveOk(t){', 'function nbSend(force){'):
    assert s.count(a) == 1, a
for a in ('NPMP', 'function npMp'):
    assert a not in s, a
# the block must come after NB's live-note wrapper of voiceOn (it wraps it) and FT-F14b's functions
assert s.index('/* end of task NP 21 */') > s.index('function nbLiveOk(t){') > s.index('function ftmpPitch(L,st){')
blk = open(os.path.join(H, 'np23_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.000 (task NP 23', '/* v%s (task NP 23' % VER, 1)
assert s.count("const VERSION='%s'" % cur) == 1
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER)
a = '/* end of task NP 21 */\n'
s = s.replace(a, a + blk + '\n', 1)
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
