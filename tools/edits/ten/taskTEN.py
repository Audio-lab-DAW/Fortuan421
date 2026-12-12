#!/usr/bin/env python3
"""task TEN: python3 tools/edits/ten/taskTEN.py index.html [VERSION]  (re-runnable: replaces its own block)"""
import sys,re,os,datetime
here=os.path.dirname(os.path.abspath(__file__))
p=sys.argv[1];s=open(p,encoding='utf-8').read()
js=open(os.path.join(here,'ten_block.js'),encoding='utf-8').read().rstrip('\n')
css=open(os.path.join(here,'ten.css'),encoding='utf-8').read().strip('\n')
assert '`' not in css and '${' not in css
blk=js.replace('/* ===== end task TEN ===== */',"{const st=document.createElement('style');st.id='tenCss';st.textContent=`\n"+css+"\n`;document.head.appendChild(st)}\n/* ===== end task TEN ===== */")
a='/* ===== task TEN (Ilja';b='/* ===== end task TEN ===== */\n'
if a in s:
    i=s.index(a);j=s.index(b,i)+len(b);s=s[:i]+s[j:]
anchor="\n}\n\n{const u=document.querySelector('#bUndo')"  # the end of the app's big code block: after task SFB and task TME
assert s.count(anchor)==1
s=s.replace(anchor,'\n'+blk+anchor)
# the light engine's mixer screens (task LSP MX): floor and wall colour become tokens the theme engine can set (same colours when unset)
LS="FLC='#0a0b0f',WLC='#121318'"
if LS in s:
    assert s.count(LS)==1
    s=s.replace(LS,"FLC='var(--lsp-flc,#0a0b0f)',WLC='var(--lsp-wlc,#121318)'/* task TEN: tokens */")
if len(sys.argv)>2:
    v=sys.argv[2];m=re.search(r"const VERSION='([0-9.]+)',BUILD='[^']*'",s);assert m
    d=datetime.date.today();s=s.replace(m.group(0),"const VERSION='%s',BUILD='%d %s %d'"%(v,d.day,d.strftime('%B'),d.year))
open(p,'w',encoding='utf-8').write(s);print('TEN block written',len(blk))
