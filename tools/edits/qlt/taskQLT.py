#!/usr/bin/env python3
"""task QLT (Ilja, 13 Dec 2026): piano roll light trim. python3 tools/edits/qlt/taskQLT.py index.html [VERSION]
Puts the QZW and PTB blocks (their sources in tools/edits/qzw, tools/edits/ptb carry the changes) back IN PLACE, and adds `quiet` to light-engine rooms:
controls inside a room's `quiet` selector take no light (no bands, no shadows). Re-runnable."""
import sys,os,subprocess
here=os.path.dirname(os.path.abspath(__file__));p=sys.argv[1]
s=open(p,encoding='utf-8').read()
for T,d in (('QZW','qzw'),('PTB','ptb')):
    js=open(os.path.join(here,'..',d,d+'_block.js'),encoding='utf-8').read().rstrip('\n');css=open(os.path.join(here,'..',d,d+'.css'),encoding='utf-8').read().strip('\n')
    assert '`' not in css and '${' not in css
    end='/* ===== end task %s ===== */'%T
    blk=js.replace(end,"{const st=document.createElement('style');st.id='%sCss';st.textContent=`\n"%d+css+"\n`;document.head.appendChild(st)}\n"+end)
    a='/* ===== task %s (Ilja'%T;i=s.index(a);j=s.index(end+'\n',i)+len(end)+1;s=s[:i]+blk+'\n'+s[j:]
a="for(const el of fx.querySelectorAll(RCV)){if(el.closest('.lspL'))continue;"
b="for(const el of fx.querySelectorAll(RCV)){if(el.closest('.lspL')||(room.quiet&&el.closest(room.quiet)))continue;/* task QLT: a room's quiet part takes no light */"
if b in s:s=s.replace(b,a)  # QLT 1 form: it also took quiet controls out of the grain's cut-outs (grain lay inside sliders and keys)
c="R0.el=el;ALL.push(R0);if(near){R0.H=lspHeight(el);C.push(R0)}"
d="R0.el=el;ALL.push(R0);if(near){R0.H=room.quiet&&el.closest(room.quiet)?0:lspHeight(el);C.push(R0)}/* task QLT 4: a room's quiet part takes no light (height 0: no band, no shadow) but stays cut out of the grain and the light pools */"
if d not in s:
    assert s.count(c)==1;s=s.replace(c,d)
if len(sys.argv)>2:
    import re,datetime
    v=sys.argv[2];m=re.search(r"const VERSION='([0-9.]+)',BUILD='[^']*'",s);assert m
    d=datetime.date.today();s=s.replace(m.group(0),"const VERSION='%s',BUILD='%d %s %d'"%(v,d.day,d.strftime('%B'),d.year))
open(p,'w',encoding='utf-8').write(s);print('QLT done')
