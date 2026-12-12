"""task IBX: puts tools/edits/ibx/ibx_block.js at the end of the app's main block (before the brace that closes it, above the #bUndo line) (replaces an earlier copy).
python3 tools/edits/ibx/apply.py [index.html]"""
import sys,os,re
here=os.path.dirname(os.path.abspath(__file__));f=sys.argv[1] if len(sys.argv)>1 else os.path.join(here,'..','..','..','index.html')
s=open(f,encoding='utf-8').read();blk=open(os.path.join(here,'ibx_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task IBX (');END='/* ===== end task IBX ===== */\n'
if a>=0:
    b=s.index(END,a)+len(END);s=s[:a]+blk+s[b:]
else:
    anchor="\n}\n\n{const u=document.querySelector('#bUndo')";assert s.count(anchor)==1,'anchor';i=s.index(anchor)+1;s=s[:i]+blk+s[i:]
open(f,'w',encoding='utf-8').write(s);print('task IBX block in place')
