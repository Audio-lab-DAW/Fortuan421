#!/usr/bin/env python3
"""Task PR2 (Ilja, 7 Dec 2026): the performance report, version 2. Applies to index.html (path as the argument, default the repo's):
 - LTP's frame ring 8192 -> 32768 frames (120 s at 240 Hz);
 - H14's recording length from LTP.recMs (was 15 s fixed) and its button label;
 - the PR2 block (pr2_block.js, beside this file) inserted before '/* ===== live fix 6 Dec (inside the main block...' (the end of the main block, so it reaches
   the app's own names). Run again after editing pr2_block.js: the old block is replaced."""
import sys, os, re
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read(); blk = open(os.path.join(HERE, 'pr2_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
def rep(old, new, n=1):
    global s
    if new in s and old not in s: return
    c = s.count(old); assert c == n, (old[:80], c); s = s.replace(old, new)
rep('const LTP_N=8192;', 'const LTP_N=32768;/* task PR2: 120 s at 240 Hz (was 8192) */')
rep("const left=Math.ceil((R.t0+15000-performance.now())/1000);", "const left=Math.ceil((R.t0+(LTP.recMs||15000)-performance.now())/1000);")
rep("if(performance.now()-R.t0>=15000){", "if(performance.now()-R.t0>=(LTP.recMs||15000)){")
rep("LTP.rec=null;btn.textContent='Record 15 seconds';", "LTP.rec=null;btn.textContent='Record '+((LTP.recMs||15000)/1000)+' seconds';")
s = re.sub(r"/\* ===== task PR2 \(Ilja.*?/\* ===== end task PR2 ===== \*/\n", lambda m: '', s, flags=re.S)
END = '/* ===== live fix 6 Dec (inside the main block, so the wrappers reach the block\'s own functions) ===== */'
assert s.count(END) == 1; s = s.replace(END, blk + END)
open(P, 'w', encoding='utf-8').write(s); print('PR2 applied to', P)
