#!/usr/bin/env python3
"""Task GNX: Generate window stage 1. Inserts gnx_block.js after the FT-F15 generators block. Re-runnable on a fresh index.html.
   python3 tools/edits/gnx/gnx_edit.py [index.html] [version]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if '(task GNX)' in s: sys.exit('already applied')
m = re.search(r"const VERSION='(\d+)\.(\d{3})'", s); cur = m.group(1) + '.' + m.group(2)
if not VER:
    n = int(m.group(1)) * 1000 + int(m.group(2)) + 1; VER = '%d.%03d' % (n // 1000, n % 1000)
blk = open(os.path.join(H, 'gnx_block.js'), encoding='utf-8').read().rstrip('\n').replace('/* v0.000 (task GNX)', '/* v%s (task GNX)' % VER, 1)
a = "FT_HOOKS.generators={open:ftgOpen,"
assert s.count(a) == 1
i = s.index(a); j = s.index("\n", i) + 1
s = s[:j] + blk + "\n" + s[j:]
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(F, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
