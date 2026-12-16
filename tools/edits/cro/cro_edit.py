#!/usr/bin/env python3
"""task CRO: the block move stops the whole block at the song start (keeps repeat chains in one piece) and cro_block.js goes
right after the CET block (idempotent). Usage: python3 cro_edit.py <repo>"""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
O="if(ad.k==='block'){const b=V.x+(x-X0)/V.ppb,dB=gsnDelta(b-ad.b0,e.altKey,ad.b0)/* task GSN */;"
N="if(ad.k==='block'){const b=V.x+(x-X0)/V.ppb;let dB=gsnDelta(b-ad.b0,e.altKey,ad.b0)/* task GSN */;if(!ad.rip&&ad.items.length){if(ad.m0===undefined)ad.m0=Math.min(...ad.items.map(i=>i.s0));if(dB<-ad.m0)dB=-ad.m0}/* task CRO: the whole block stops at the song start, so repeats never split */"
if N not in s:
    assert s.count(O)==1,'block move anchor';s=s.replace(O,N)
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'cro_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
A='/* ===== task CRO (16 Dec 2026';Z='/* ===== end of task CRO ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    E='/* ===== end of task CET ===== */\n';k=s.index(E)+len(E);s=s[:k]+blk+s[k:]
open(p,'w',encoding='utf-8').write(s);print('ok')
