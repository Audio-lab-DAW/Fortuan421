"""task LFS: puts tools/edits/lfs/lfs_block.js just above the task VRC block (end of the app's main block); replaces an earlier copy.
python3 tools/edits/lfs/apply.py [index.html]"""
import sys,os
here=os.path.dirname(os.path.abspath(__file__));f=sys.argv[1] if len(sys.argv)>1 else os.path.join(here,'..','..','..','index.html')
s=open(f,encoding='utf-8').read();blk=open(os.path.join(here,'lfs_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task LFS (');END='/* ===== end task LFS ===== */\n'
if a>=0:
    b=s.index(END,a)+len(END);s=s[:a]+blk+s[b:]
else:
    anchor='/* ===== task VRC (';assert s.count(anchor)==1,'anchor';i=s.index(anchor);s=s[:i]+blk+s[i:]
H0="const st=MOD.st.get(m.id)||{v:0,ph:0};MOD.st.set(m.id,st);const b=curDisp();let v=0;"
H1=H0.replace('const b=curDisp()','const b=MOD.bAt!=null?MOD.bAt:curDisp()')
if H1 not in s:
    assert s.count(H0)==1,'MLF hook anchor';s=s.replace(H0,H1)
open(f,'w',encoding='utf-8').write(s);print('task LFS block in place')
