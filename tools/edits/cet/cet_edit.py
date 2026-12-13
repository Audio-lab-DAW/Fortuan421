#!/usr/bin/env python3
"""task CET: repeat tab + resize hairline on clip ends (Ilja's picks, 13 Dec 2026). Idempotent; the block sits right after task CHL's.
Usage: python3 tools/edits/cet/cet_edit.py index.html [version]"""
import sys,os,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';ver=sys.argv[2] if len(sys.argv)>2 else None
s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'cet_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
A='/* ===== task CET (13 Dec 2026';Z='/* ===== end of task CET ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    M='/* ===== end of task CHL ===== */\n';k=s.index(M)+len(M);s=s[:k]+blk+s[k:]
if ver: s=re.sub(r"const VERSION='[\d.]+'","const VERSION='%s'"%ver,s,count=1)
open(p,'w',encoding='utf-8').write(s);print('ok')
