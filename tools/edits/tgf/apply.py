#!/usr/bin/env python3
"""task TGF: track groups fold (animated), indent + wrap frame, folder-tab header, live drag reorder in/out of groups.
   python3 tools/edits/tgf/apply.py [index.html]"""
import sys, os, re
D = os.path.dirname(os.path.abspath(__file__)); F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
rd = lambda n: open(os.path.join(D, n), encoding='utf-8').read().rstrip('\n')
if 'task TGF' in s: print('already applied'); sys.exit(0)
old_lr = re.search(r"function layoutRows\(\)\{LH=uvLaneH\(\);let y=0;HIDT=new WeakSet\(\);for\(const t of S\.tracks\)if\(grpAnc\(t\)\.some\(g=>g\.fold\)\)HIDT\.add\(t\);TRY=S\.tracks\.map\(t=>\{const r=y;if\(!HIDT\.has\(t\)\)y\+=V\.th\+\(\(t\.lanes&&t\.lanes\.length\)\|\|0\)\*LH;return r\}\);TOTH=y\}\n", s)
assert old_lr, 'layoutRows anchor'
s = s[:old_lr.start()] + rd('layout.js') + '\n' + s[old_lr.end():]
a = "/* the group lane shows a summary of the clips inside it */\nfunction drawGroupLanes("
i = s.index(a); j = s.index('\n', s.index('\n', i) + 1); j = s.index('\n', j + 1)  # after the 2-line function
assert s[i:j].count('function drawGroupLanes') == 1
s = s[:j + 1] + rd('main.js') + '\n' + s[j + 1:]
d0 = s.index(" /* track grab: pull the track number up or down to reorder;")
d1 = s.index(" const LS=new Map();", d0)
assert d1 - d0 < 3000
s = s[:d0] + rd('drag.js') + '\n' + s[d1:]
open(F, 'w', encoding='utf-8').write(s); print('applied')
