#!/usr/bin/env python3
"""task ALV: insert (or refresh) the live value line block at the end of the main script block. Idempotent."""
import sys,os,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(__file__),'alv_block.js'),encoding='utf-8').read().rstrip('\n')
B='/* task ALV (13 Dec 2026)';E='window.ALV_HOOKS={'
if B in s:
  a=s.index(B);z=s.index('\n',s.index(E,a))
  s=s[:a]+blk+s[z:]
else:
  anchor="\n}\n\n{const u=document.querySelector('#bUndo')"
  assert s.count(anchor)==1,'anchor'
  i=s.index(anchor)
  s=s[:i]+'\n'+blk+s[i:]
open(p,'w',encoding='utf-8').write(s);print('ALV block in place')
