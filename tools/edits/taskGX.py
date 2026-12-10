#!/usr/bin/env python3
"""task GX (10 Dec 2026): glass engines as one system (see taskGX_block.js). Inserts the block right after the devices glass (DVG) hook.
Idempotent: replaces an earlier copy of the block. Needs task GF (gfK) for the clear table. Usage: taskGX.py [index.html]"""
import sys, os, re
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
blk = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskGX_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
a0 = '/* ===== task GX (10 Dec 2026'; a1 = '/* ===== end of task GX ===== */\n'
if a0 in s:
    i = s.index(a0); j = s.index(a1, i) + len(a1); s = s[:i] + blk + s[j:]
else:
    anchor = "{const _gt=glfTick;glfTick=function(now){const r=_gt.apply(this,arguments);try{dvgTick(now)}"
    if s.count(anchor) != 1: sys.exit('anchor')
    i = s.index(anchor); j = s.index('\n', i) + 1; s = s[:j] + blk + s[j:]
# the header strip over the ruler (live fix H33, its own small 2D blur) follows Frosting like the engine
old = "c.filter='blur('+(1.6*dpr).toFixed(1)+'px) saturate(1.3)'"
new = "c.filter='blur('+(1.6*dpr*gxFr()).toFixed(1)+'px) saturate(1.3)'/* task GX */"
if new not in s:
    if s.count(old) != 1: sys.exit('anchor lfHrFeed')
    s = s.replace(old, new)
open(p, 'w', encoding='utf-8').write(s)
print('ok')
