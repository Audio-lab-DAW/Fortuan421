# task SSE: inserts tools/edits/sse_block.js after task PNS's block in index.html
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if '===== task SSE' in s: sys.exit('already applied')
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'sse_block.js'),encoding='utf-8').read()
a='/* ===== end of task PNS ===== */\n'
assert s.count(a)==1
s=s.replace(a,a+blk,1)
open(p,'w',encoding='utf-8').write(s);print('ok')
