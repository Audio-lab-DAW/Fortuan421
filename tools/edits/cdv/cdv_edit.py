#!/usr/bin/env python3
"""task CDV: clip devices core + Audio Clip device. Idempotent. Usage: python3 cdv_edit.py <repo>"""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    if b in s: return
    c=s.count(a)
    if c!=n: raise SystemExit('anchor count %d != %d: %s'%(c,n,a[:80]))
    s=s.replace(a,b)
# the clip's cached picture and the Map redraw when its clip devices change
rep("+'|'+BUFS.has(c.buf)+'|'+(c.warp?warpSig(c):'')}","+'|'+BUFS.has(c.buf)+'|'+(c.warp?warpSig(c):'')+(c.cd?cdvSig(c):'')}")
rep("+(c.notes?c.notes.length:c.buf)+(c.warp?warpSig(c):'')}","+(c.notes?c.notes.length:c.buf)+(c.warp?warpSig(c):'')+(c.cd?cdvSig(c):'')}")
rep("c.env?JSON.stringify(c.env):0,c.warp?warpSig(c):0]","c.env?JSON.stringify(c.env):0,c.warp?warpSig(c):0,c.cd?cdvSig(c):0]")
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'cdv_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
A='/* ===== task CDV (13 Dec 2026)';Z='/* ===== end of task CDV ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    M='/* ===== end of task CHL ===== */\n';k=s.index(M)+len(M);s=s[:k]+blk+s[k:]
open(p,'w',encoding='utf-8').write(s);print('ok')
