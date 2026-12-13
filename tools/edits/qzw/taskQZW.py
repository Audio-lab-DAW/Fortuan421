#!/usr/bin/env python3
"""task QZW: python3 tools/edits/qzw/taskQZW.py index.html [VERSION]  (re-runnable: replaces its own block)"""
import sys,re,os,datetime
here=os.path.dirname(os.path.abspath(__file__))
p=sys.argv[1];s=open(p,encoding='utf-8').read()
js=open(os.path.join(here,'qzw_block.js'),encoding='utf-8').read().rstrip('\n')
css=open(os.path.join(here,'qzw.css'),encoding='utf-8').read().strip('\n')
assert '`' not in css and '${' not in css
blk=js.replace('/* ===== end task QZW ===== */',"{const st=document.createElement('style');st.id='qzwCss';st.textContent=`\n"+css+"\n`;document.head.appendChild(st)}\n/* ===== end task QZW ===== */")
a='/* ===== task QZW (Ilja';b='/* ===== end task QZW ===== */\n'
if a in s:
    i=s.index(a);j=s.index(b,i)+len(b);s=s[:i]+s[j:]
anchor="\n}\n\n{const u=document.querySelector('#bUndo')"  # the end of the app's big code block
assert s.count(anchor)==1
s=s.replace(anchor,'\n'+blk+'\n'+anchor,1) if False else s.replace(anchor,'\n'+blk+anchor)
if len(sys.argv)>2:
    v=sys.argv[2];m=re.search(r"const VERSION='([0-9.]+)',BUILD='[^']*'",s);assert m
    d=datetime.date.today();s=s.replace(m.group(0),"const VERSION='%s',BUILD='%d %s %d'"%(v,d.day,d.strftime('%B'),d.year))
open(p,'w',encoding='utf-8').write(s);print('QZW block written',len(blk))
