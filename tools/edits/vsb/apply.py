"""task VSB: puts tools/edits/vsb/vsb_block.js right after task VPW's block (replacing an earlier copy).
python3 tools/edits/vsb/apply.py [index.html]"""
import sys,os
here=os.path.dirname(os.path.abspath(__file__));f=sys.argv[1] if len(sys.argv)>1 else os.path.join(here,'..','..','..','index.html')
s=open(f,encoding='utf-8').read();blk=open(os.path.join(here,'vsb_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task VSB (');END='/* ===== end task VSB ===== */\n'
if a>=0:
    b=s.index(END,a)+len(END);s=s[:a]+blk+s[b:]
else:
    V='/* ===== end task VPW ===== */\n';assert s.count(V)==1,'VPW anchor';i=s.index(V)+len(V);s=s[:i]+blk+s[i:]
open(f,'w',encoding='utf-8').write(s);print('task VSB block in place')
