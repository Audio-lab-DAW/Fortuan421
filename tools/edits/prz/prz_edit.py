#!/usr/bin/env python3
# task PRZ (Ilja, 13 Dec 2026): pad and key pressure (aftertouch). Puts tools/edits/prz/prz_block.js at the end of the main block,
# after task PHM (it wraps the Push 1 and Generic MIDI handlers outside every earlier block). Run again = the block is replaced.
import os,re
h=os.path.dirname(os.path.abspath(__file__));p=os.path.join(h,'..','..','..','index.html');s=open(p,encoding='utf-8').read()
blk=open(os.path.join(h,'prz_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
s=re.sub(r"/\* ===== task PRZ \(Ilja.*?/\* ===== end task PRZ ===== \*/\n",'',s,flags=re.S)
A="}\n\n{const u=document.querySelector('#bUndo'),g=u&&u.parentElement,t=document.getElementById('ptabs')"
assert s.count(A)==1,('anchor',s.count(A))
s=s.replace(A,blk+A)
open(p,'w',encoding='utf-8').write(s);print('ok')
