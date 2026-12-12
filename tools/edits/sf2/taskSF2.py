#!/usr/bin/env python3
"""task SF2: python3 tools/edits/sf2/taskSF2.py index.html [VERSION]  (re-runnable: replaces its own block)"""
import sys,re,os,datetime
here=os.path.dirname(os.path.abspath(__file__))
p=sys.argv[1];s=open(p,encoding='utf-8').read()
js=open(os.path.join(here,'sf2_block.js'),encoding='utf-8').read().rstrip('\n')
css=open(os.path.join(here,'sf2.css'),encoding='utf-8').read().strip('\n')
assert '`' not in css and '${' not in css
blk=js.replace('/* ===== end task SF2 ===== */',"{const st=document.createElement('style');st.id='sf2Css';st.textContent=`\n"+css+"\n`;document.head.appendChild(st)}\n/* ===== end task SF2 ===== */")
a='/* ===== task SF2 (Ilja';b='/* ===== end task SF2 ===== */\n'
if a in s:
    i=s.index(a);j=s.index(b,i)+len(b);s=s[:i]+s[j:]
anchor="\n}\n\n{const u=document.querySelector('#bUndo')"  # the end of the app's big code block: after task SFB, TME and SF2
assert s.count(anchor)==1
s=s.replace(anchor,'\n'+blk+anchor)
if len(sys.argv)>2:
    v=sys.argv[2];m=re.search(r"const VERSION='([0-9.]+)',BUILD='[^']*'",s);assert m
    d=datetime.date.today();s=s.replace(m.group(0),"const VERSION='%s',BUILD='%d %s %d'"%(v,d.day,d.strftime('%B'),d.year))
open(p,'w',encoding='utf-8').write(s);print('SF2 block written',len(blk))
