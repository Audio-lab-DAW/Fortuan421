#!/usr/bin/env python3
"""task CDR: repair devices + spectral editor on audio clips (plugs into task CDV's hooks). Idempotent. Usage: python3 cdr_edit.py <repo>"""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
here=os.path.dirname(os.path.abspath(__file__))
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
pg=open(os.path.join(here,'cdr_page.js'),encoding='utf-8').read();wk=open(os.path.join(here,'cdr_worker.js'),encoding='utf-8').read().rstrip('\n')
blk=pg.replace('/*@@WORKER@@*/',wk).rstrip('\n')+'\n'
A='/* ===== task CDR (13 Dec 2026)';Z='/* ===== end of task CDR ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    M='/* ===== end of task CSL ===== */\n';k=s.index(M)+len(M);s=s[:k]+blk+s[k:]
open(p,'w',encoding='utf-8').write(s);print('ok')
