#!/usr/bin/env python3
"""Task NP 26 (lane V): Capture's sound buffer from 421Thalamus (page side; the engine side is native/engine/mix/np_retro.h).
   Anchored, re-runnable on a fresh index.html.   python3 tools/feature-lab/np/np26.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task NP 26, lane V)' in s: sys.exit('already applied')
for a in ('/* end of task NP 25 */', 'async function capListen(src){', 'function capUnhook(){', 'function capSetSec(v){',
          'let CAPRES=null;function capMsg(e){', "RBUF.node.port.postMessage({t:'get',n:sec*ctx.sampleRate})", 'function nbApi(){'):
    assert s.count(a) == 1, a
for a in ('NPRT', 'function npRt'):
    assert a not in s, a
blk = open(os.path.join(H, 'np26_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.000 (task NP 26', '/* v%s (task NP 26' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = '/* end of task NP 25 */'
s = s.replace(a, a + '\n' + blk, 1)
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
