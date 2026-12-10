#!/usr/bin/env python3
"""task AAP: automation ＋ (add lane, searchable, ranked) and the automation button's settings menu. Idempotent. Usage: python3 aap_edit.py <repo> [version]"""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
here=os.path.dirname(os.path.abspath(__file__))
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1,opt=False):
    global s
    if b in s or (opt and a not in s):return
    c=s.count(a)
    if c!=n:raise SystemExit('anchor count %d!=%d: %s'%(c,n,a[:80]))
    s=s.replace(a,b)
# "last moved" stamps: only when a value really changed by hand (pmScan already finds the change)
rep("let PSEL={id:null,set:new Set()};let PAR=null,PAT=0,PD=null,PAREG=new Map(),PALAST=new Map(),PASESS=new Map();",
    "let PSEL={id:null,set:new Set()};let PAR=null,PAT=0,PD=null,PAREG=new Map(),PALAST=new Map(),PASESS=new Map(),AAPT=new Map();")
rep("    if(MAC.learn)macLearn(e,last,n);if(!e.id.startsWith('x:'))macFollow(e,n);\n    if(paArmed(e.owner))paRec(e.id,n,now);else if(!d&&aqoUser(now)",
    "    if(MAC.learn)macLearn(e,last,n);if(!e.id.startsWith('x:'))macFollow(e,n);if(!d&&aqoUser(now))AAPT.set(e.id,now);\n    if(paArmed(e.owner))paRec(e.id,n,now);else if(!d&&aqoUser(now)")
# v1.067: the ＋ is no longer inside the first lane's row (it has its own group at the top right, placed by aapPlace)
rep("${(t.lanes||[]).map((k,li)=>`<div class=\"lhd${aqoLaneOff(t,k)?' aqof':''}\"","${(t.lanes||[]).map(k=>`<div class=\"lhd${aqoLaneOff(t,k)?' aqof':''}\"",opt=True)
rep("<button data-la=\"x\" title=\"Hide lane\">✕</button>${li===0?aapBtn(t):''}<i class=\"lrz\"","<button data-la=\"x\" title=\"Hide lane\">✕</button><i class=\"lrz\"")
# the ＋ is a yellow lamp in the light engine, like the lanes button
rep("SOFT='#bTM',TINT='.lnb.on',","SOFT='#bTM',TINT='.lnb.on,.aapP.on',")
rep("'#hdrin .hdr .lnb':'Automation lanes|Click to open or close the lanes under this track. Right-click to choose which lanes, and to switch Read and Write.|autlanes',",
    "'#hdrin .hdr .lnb':'Automation lanes|Click to open or close the lanes under this track. Add a lane with the ＋ at the top right of its lanes. Right-click for automation settings.|autlanes',")
# v1.069 (Ilja, 21:49): no Volume lane by default. An open automation area with no lane is one empty row ('+' in t.lanes) with only the ＋.
rep("if(!t.lanes.length)t.lanes=['vol']}\n  renderHeaders();changed(false);dirty=true}","if(!t.lanes.length)t.lanes=['+']}\n  renderHeaders();changed(false);dirty=true}")
rep("if(!t.lanes.length)t.lanes=['vol']}}","if(!t.lanes.length)t.lanes=['+']}}")
rep("const LI=laneInfo(k),col=LI.col,vy=v=>top+3+(1-v)*(LH-6),d=LI.def;","if(k==='+')return;const LI=laneInfo(k),col=LI.col,vy=v=>top+3+(1-v)*(LH-6),d=LI.def;")
rep("if(/^tk:/.test(k))return;const LI=laneInfo(k),col=gleCol(LI.col)","if(/^tk:/.test(k)||k==='+')return;const LI=laneInfo(k),col=gleCol(LI.col)")
rep("${(()=>{const n=(t.lanes&&t.lanes.length)||ENVK","${(()=>{const n=(t.lanes&&t.lanes.filter(k=>k!=='+').length)||ENVK")
rep("${(t.lanes||[]).map(k=>`<div class=\"lhd","${(t.lanes||[]).map(k=>k==='+'?aapEmpty(t):`<div class=\"lhd")
# v1.086 (Ilja, 23:18): the lane's name on its own line above the lane's buttons, when the lane is tall enough (class lh2 on #hdrin)
rep("hdrin.classList.toggle('big',V.th>=92);","hdrin.classList.toggle('big',V.th>=92);hdrin.classList.toggle('lh2',LH>=28);")
blk=open(os.path.join(here,'aap_block.js'),encoding='utf-8').read().rstrip('\n')+'\n';A='/* ===== task AAP (10 Dec 2026';Z='/* ===== end of task AAP ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    k=s.index("\n}\n\n{const u=document.querySelector('#bUndo')")+1;s=s[:k]+blk+s[k:]
if len(sys.argv)>2:
    import re;s=re.sub(r"VERSION='\d+\.\d+'","VERSION='%s'"%sys.argv[2],s,count=1)
open(p,'w',encoding='utf-8').write(s);print('ok')
