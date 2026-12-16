# task QLV: inserts the block right after "end task PIC". Re-runnable: python3 tools/edits/qlv/qlv_edit.py [index.html]
import re,sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';d=__file__.rsplit('/',1)[0]
s=open(p,encoding='utf-8').read();B=open(d+'/qlv_block.js',encoding='utf-8').read().rstrip('\n')+'\n'
s=re.sub(r'/\* ===== task QLV \(Ilja.*?/\* ===== end task QLV ===== \*/\n','',s,flags=re.S)
a='/* ===== end task PIC ===== */\n';assert s.count(a)==1;s=s.replace(a,a+B,1)
open(p,'w',encoding='utf-8').write(s);print('ok')
