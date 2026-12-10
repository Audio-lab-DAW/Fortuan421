#!/usr/bin/env python3
"""task MLF: insert mlf_block.js before the main script's end (idempotent). Usage: python3 mlf_edit.py <repo>"""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'mlf_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
A='/* ===== task MLF (10 Dec 2026';Z='/* ===== end of task MLF ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    k=s.index("\n}\n\n{const u=document.querySelector('#bUndo')")+1;s=s[:k]+blk+s[k:]
open(p,'w',encoding='utf-8').write(s);print('ok')
