#!/usr/bin/env python3
"""task CLG (Ilja, 14 Dec 2026): Where it clipped window. Re-runnable: inserts tools/edits/clg_block.js after the NI-1b block
and adds two one-line hooks (NI_clipSeen -> clgHit with a hit count, meters() -> clgRec)."""
import os,sys
R=os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..'));P=os.path.join(R,'index.html')
s=open(P,encoding='utf-8').read();blk=open(os.path.join(R,'tools/edits/clg_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task CLG (Ilja, 14 Dec)');
if a>=0:
    z=s.find('/* ===== end of task CLG ===== */',a);z=s.index('\n',z)+1;s=s[:a]+blk+s[z:]
else:
    m='/* ===== end of lane D NI-1b ===== */\n';i=s.index(m)+len(m);s=s[:i]+blk+s[i:]
def rep(old,new):
    global s
    if new in s: return
    assert s.count(old)==1,old[:60];s=s.replace(old,new)
rep("if(e.src===src&&e.proj===pj&&now-e.w<1500&&Math.abs(b-e.lb)<2){",
    "if(e.src===src&&e.proj===pj&&now-e.w<1500&&Math.abs(b-e.lb)<2&&(UI.clgX===false||e.bar==null||e.bar===barPos(b+2e-3).bar)){")
rep("if(db>e.db||(sat&&!e.sat)){e.db=db;e.t=b;e.sat=sat}e.lb=b;e.w=now;return}}",
    "if(db>e.db||(sat&&!e.sat)){e.db=db;e.t=b;e.sat=sat}e.lb=b;if(now-e.w>120)e.n=(e.n||1)+1;e.w=now;if(typeof clgHit==='function')clgHit(e);return}}")
rep("C.log.push(e);if(C.log.length>C.max)C.log.shift();C.last=e;",
    "e.n=1;e.bar=barPos(b+2e-3).bar;C.log.push(e);if(C.log.length>C.max)C.log.shift();C.last=e;if(typeof clgHit==='function')clgHit(e);")
rep("if(pk>-6&&typeof NI_clipSeen==='function')NI_clipSeen('master',pk);",
    "if(pk>-6&&typeof NI_clipSeen==='function')NI_clipSeen('master',pk);if(typeof clgRec==='function')clgRec(pk);")
open(P,'w',encoding='utf-8').write(s);print('CLG applied')
