"""task SAR: puts tools/edits/sar/sar_block.js at the end of the app's main block (above the #bUndo line; replaces an earlier copy)
and keeps computer-audio tracks out of 421Thalamus's recording list (one filter in task NB's recStart). Idempotent.
python3 tools/edits/sar/apply.py [index.html]"""
import sys,os
here=os.path.dirname(os.path.abspath(__file__));f=sys.argv[1] if len(sys.argv)>1 else os.path.join(here,'..','..','..','index.html')
s=open(f,encoding='utf-8').read();blk=open(os.path.join(here,'sar_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task SAR (');END='/* ===== end task SAR ===== */\n'
if a>=0:
    b=s.index(END,a)+len(END);s=s[:a]+blk+s[b:]
else:
    anchor="\n}\n\n{const u=document.querySelector('#bUndo')";assert s.count(anchor)==1,'anchor';i=s.index(anchor)+1;s=s[:i]+blk+s[i:]
old="aud=S.tracks.filter(t=>t.arm&&t.kind==='audio'),self=this"
new="aud=S.tracks.filter(t=>t.arm&&t.kind==='audio'&&!(t.sar&&UI.sarX!==false)/* task SAR: computer audio records in the browser */),self=this"
if new not in s:
    assert s.count(old)==1,'NB recStart filter';s=s.replace(old,new)
open(f,'w',encoding='utf-8').write(s);print('task SAR block in place')
