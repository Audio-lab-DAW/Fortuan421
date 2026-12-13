"""task SBD: puts tools/edits/sbd/sbd_block.js at the end of the app's main block, after task IBX and task MXT (replaces an earlier copy).
python3 tools/edits/sbd/apply.py [index.html]"""
import sys,os
here=os.path.dirname(os.path.abspath(__file__));f=sys.argv[1] if len(sys.argv)>1 else os.path.join(here,'..','..','..','index.html')
s=open(f,encoding='utf-8').read();blk=open(os.path.join(here,'sbd_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task SBD (');END='/* ===== end task SBD ===== */\n'
if a>=0:
    b=s.index(END,a)+len(END);s=s[:a]+blk+s[b:]
else:
    anchor="\n}\n\n{const u=document.querySelector('#bUndo')";assert s.count(anchor)==1,'anchor';i=s.index(anchor)+1;s=s[:i]+blk+s[i:]
open(f,'w',encoding='utf-8').write(s);print('task SBD block in place')
