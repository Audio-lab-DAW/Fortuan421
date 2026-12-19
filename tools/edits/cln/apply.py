#!/usr/bin/env python3
"""Task CLN: chord lane on the timeline + follow mode. Puts tools/edits/cln/cln_block.js after task MRN's block (refreshed on a re-run),
adds the lane height to TMPH (the rows under the section strip) and one draw call after the tempo lane / energy arc in drawArr.
python3 tools/edits/cln/apply.py [index.html]"""
import sys,os
here=os.path.dirname(os.path.abspath(__file__));f=sys.argv[1] if len(sys.argv)>1 else os.path.join(here,'..','..','..','index.html')
s=open(f,encoding='utf-8').read();blk=open(os.path.join(here,'cln_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task CLN (Ilja, 19 Dec');END='/* ===== end task CLN ===== */\n'
if a>=0:
    b=s.index(END,a)+len(END);s=s[:a]+blk+s[b:]
else:
    V='/* ===== end task MRN ===== */\n';assert s.count(V)==1,'MRN anchor';i=s.index(V)+len(V);s=s[:i]+blk+s[i:]
o1="const TMPH=()=>(UI.tempoLane?44:0)+NI_arcH();"
n1="const TMPH=()=>(UI.tempoLane?44:0)+NI_arcH()+(typeof clnLaneH==='function'?clnLaneH():0)/* task CLN: chord lane */;"
if o1 in s: s=s.replace(o1,n1)
else: assert n1 in s,'TMPH anchor'
o2="if(UI.tempoLane)drawTempoLane(g,w);if(NI_arcH())NI_arcDraw(g,w);"
n2="if(UI.tempoLane)drawTempoLane(g,w);if(NI_arcH())NI_arcDraw(g,w);if(typeof clnDraw==='function')clnDraw(g,w);/* task CLN */"
if o2 in s and n2 not in s: s=s.replace(o2,n2)
else: assert n2 in s,'drawArr anchor'
open(f,'w',encoding='utf-8').write(s);print('task CLN block in place')
