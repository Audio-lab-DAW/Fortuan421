#!/usr/bin/env python3
"""Task WG (13 Dec 2026): linked warp of several audio clips (stay linked until Unlink). Re-runnable. Run AFTER tools/edits/wz and tools/edits/wq.
python3 tools/edits/wg/wg_edit.py index.html [version]"""
import sys,os,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
ver=sys.argv[2] if len(sys.argv)>2 else '?'
s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wg_block.js'),encoding='utf-8').read().replace('vVERSION','v'+ver)
END='/* ===== end task WG ===== */\n'
m=re.search(r'/\* v[0-9.?]+ \(task WG, Ilja 13 Dec 2026',s)
if m:
    s=s[:m.start()]+blk+s[s.index(END)+len(END):]
else:
    anchor='/* ===== end task WQ ===== */\n'
    if s.count(anchor)!=1: raise SystemExit('block anchor')
    s=s.replace(anchor,anchor+blk)
open(p,'w',encoding='utf-8').write(s)
print('ok')
