#!/usr/bin/env python3
"""Task CLV (15 Dec 2026): clip view (full clip grid) and arrangement-only view. Re-runnable.
python3 tools/edits/clv/clv_edit.py index.html [version]"""
import sys,os,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
ver=sys.argv[2] if len(sys.argv)>2 else '?'
s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'clv_block.js'),encoding='utf-8').read().replace('vVERSION','v'+ver)
END='/* ===== end task CLV ===== */\n'
m=re.search(r'/\* v[0-9.?]+ \(task CLV, Ilja 15 Dec 2026\)',s)
if m:
    a=m.start();b=s.index(END,a)+len(END);s=s[:a]+blk+s[b:]
else:
    anchor="\n}\n\n{const u=document.querySelector('#bUndo')"
    if s.count(anchor)!=1: raise SystemExit('block anchor')
    s=s.replace(anchor,"\n"+blk+anchor[1:])
open(p,'w',encoding='utf-8').write(s)
print('ok')
