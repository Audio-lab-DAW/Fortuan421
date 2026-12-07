#!/usr/bin/env python3
"""Task PR3 (Ilja, 7 Dec 2026): speed round 2. Inserts pr3_block.js (beside this file) before the live fix marker (inside the main block,
so it can wrap the block's own functions). Run again after editing the block: the old one is replaced."""
import sys, os, re
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read(); blk = open(os.path.join(HERE, 'pr3_block.js'), encoding='utf-8').read().rstrip('\n') + '\n'
s = re.sub(r"/\* ===== task PR3 \(Ilja.*?/\* ===== end task PR3 ===== \*/\n", lambda m: '', s, flags=re.S)
END = '/* ===== live fix 6 Dec (inside the main block, so the wrappers reach the block\'s own functions) ===== */'
assert s.count(END) == 1; s = s.replace(END, blk + END)
open(P, 'w', encoding='utf-8').write(s); print('PR3 applied to', P)
