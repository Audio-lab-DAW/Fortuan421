#!/usr/bin/env python3
# task PHM (Ilja, 13 Dec 2026): Push 1 Repeat, Scales and Quantize tell a short press from a hold (preview at once, real switch at the
# release, hold page after the hold time). Puts tools/edits/phm_block.js at the end of the main block, after task PQZ's Push code
# (it wraps the Push message handler outside every earlier block). Run again = the block is replaced.
import os,re
h=os.path.dirname(os.path.abspath(__file__));p=os.path.join(h,'..','..','index.html');s=open(p,encoding='utf-8').read()
blk=open(os.path.join(h,'phm_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
s=re.sub(r"/\* ===== task PHM \(Ilja.*?/\* ===== end task PHM ===== \*/\n",'',s,flags=re.S)
A="}\n\n{const u=document.querySelector('#bUndo'),g=u&&u.parentElement,t=document.getElementById('ptabs')"
assert s.count(A)==1,('anchor',s.count(A))
s=s.replace(A,blk+A)
open(p,'w',encoding='utf-8').write(s);print('ok')
