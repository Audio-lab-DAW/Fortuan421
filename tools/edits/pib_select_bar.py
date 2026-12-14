#!/usr/bin/env python3
# task PIB (Ilja, 14 Dec 2026): selection bar on the Push 1 screen. Puts tools/edits/pib_block.js right after task PHM's block
# (it needs ctlSend, p1pMirPaint, ctlPagePaint and phmLine above it). Run again = the block is replaced.
import os,re
h=os.path.dirname(os.path.abspath(__file__));p=os.path.join(h,'..','..','index.html');s=open(p,encoding='utf-8').read()
blk=open(os.path.join(h,'pib_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
s=re.sub(r"/\* ===== task PIB \(Ilja.*?/\* ===== end task PIB ===== \*/\n",'',s,flags=re.S)
A="/* ===== end task PHM ===== */\n"
assert s.count(A)==1,('anchor',s.count(A))
s=s.replace(A,A+blk)
open(p,'w',encoding='utf-8').write(s);print('ok')
