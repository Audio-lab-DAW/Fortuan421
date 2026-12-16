# task PRM: re-runnable; inserts prm_block.js after the end of task PIC in index.html
import sys,os,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'prm_block.js'),encoding='utf-8').read().rstrip('\n')
s=re.sub(r'\n/\* ===== task PRM .*?/\* ===== end task PRM ===== \*/','',s,flags=re.S)
a='/* ===== end task PIC ===== */';assert s.count(a)==1
s=s.replace(a,a+'\n'+blk,1);open(p,'w',encoding='utf-8').write(s);print('task PRM block in')
