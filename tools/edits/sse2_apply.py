# task SSE 2: inserts tools/edits/sse2_block.js after task SSE's block
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if '===== task SSE 2' in s: sys.exit('already applied')
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'sse2_block.js'),encoding='utf-8').read()
a='/* ===== end of task SSE ===== */\n'
assert s.count(a)==1
s=s.replace(a,a+blk,1);open(p,'w',encoding='utf-8').write(s);print('ok')
