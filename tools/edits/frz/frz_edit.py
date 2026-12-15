#!/usr/bin/env python3
"""task FRZ: stall recorder (long-animation-frame), kept stalls, note, report lines. Idempotent; the block sits right after task CET's.
Usage: python3 tools/edits/frz/frz_edit.py index.html [version]"""
import sys,os,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';ver=sys.argv[2] if len(sys.argv)>2 else None
s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'frz_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
A='/* ===== task FRZ (15 Dec 2026';Z='/* ===== end of task FRZ ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    M='/* ===== end of task CET ===== */\n';k=s.index(M)+len(M);s=s[:k]+blk+s[k:]
# the frame batch names the callback that ran long (hook B.tm, unset = as before)
i=s.index(' const pcuFire=function(t){');j=s.index('\n',i);L=s[i:j]
if 'B.tm?B.tm(f,t,id):f(t)' not in L:
    n=L.count('try{f(t)}catch(e){');assert n==3,n
    s=s[:i]+L.replace('try{f(t)}catch(e){','try{B.tm?B.tm(f,t,id):f(t)}catch(e){')+s[j:]
if ver: s=re.sub(r"const VERSION='[\d.]+'","const VERSION='%s'"%ver,s,count=1)
open(p,'w',encoding='utf-8').write(s);print('ok')
