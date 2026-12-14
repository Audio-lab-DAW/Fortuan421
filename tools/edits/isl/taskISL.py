#!/usr/bin/env python3
"""task ISL: python3 tools/edits/isl/taskISL.py index.html [VERSION]  (re-runnable: replaces its own block and report line)"""
import sys,re,os,datetime
here=os.path.dirname(os.path.abspath(__file__))
p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(here,'isl_block.js'),encoding='utf-8').read().rstrip('\n')
a='/* ===== task ISL (Ilja';b='/* ===== end task ISL ===== */\n'
if a in s:
    i=s.index(a);j=s.index(b,i)+len(b);s=s[:i]+s[j:]
anchor="\n}\n\n{const u=document.querySelector('#bUndo')"
assert s.count(anchor)==1
s=s.replace(anchor,'\n'+blk+anchor)
# one line in the performance report, before task GV's line
rep=" try{L.push(ISL.txt())}catch(e){}\n"
s=s.replace(rep,'')
ga=" L.push('Scrolling and zooming measure (task GV, Settings > General > Developer): '"
assert s.count(ga)==1
s=s.replace(ga,rep+ga)
if len(sys.argv)>2:
    v=sys.argv[2];m=re.search(r"const VERSION='([0-9.]+)',BUILD='[^']*'",s);assert m
    d=datetime.date.today();s=s.replace(m.group(0),"const VERSION='%s',BUILD='%d %s %d'"%(v,d.day,d.strftime('%B'),d.year))
open(p,'w',encoding='utf-8').write(s);print('ISL block written',len(blk))
