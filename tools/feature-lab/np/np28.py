#!/usr/bin/env python3
"""Task NP 28 (lane V): a MIDI keyboard's keys reach 421Thalamus without waiting for the page (the shell's listening
   window sends them; desktop/lt-midi.js by np28_shell.py). Page block. Anchored, re-runnable on a fresh index.html.   python3 tools/feature-lab/np/np27.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task NP 28, lane V)' in s: sys.exit('already applied')
for a in ('/* end of task NP 27 */', 'function ltFastPorts(){', 'function ltFastBlk(){', 'const ltMfx=t=>',
          'const ltFastOK=()=>', 'function nbLiveOk(t){', 'function npLfTakes(t){', 'function npLfOn(){', 'const NPMP={'):
    assert s.count(a) == 1, a
for a in ('NPFM', 'function npFm'):
    assert a not in s, a
blk = open(os.path.join(H, 'np28_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.000 (task NP 28', '/* v%s (task NP 28' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = '/* end of task NP 27 */'
s = s.replace(a, a + '\n' + blk, 1)
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
