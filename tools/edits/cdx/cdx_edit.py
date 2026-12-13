#!/usr/bin/env python3
"""task CDX: gain line + Clip FX on audio clips (plugs into task CDV's hooks). Idempotent. Usage: python3 cdx_edit.py <repo>"""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'cdx_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
A='/* ===== task CDX (13 Dec 2026)';Z='/* ===== end of task CDX ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    M='/* ===== end of task CDV ===== */\n';k=s.index(M)+len(M);s=s[:k]+blk+s[k:]
open(p,'w',encoding='utf-8').write(s);print('ok')
