# task TCL: inserts tcl_block.js after "end task AED". Re-runnable.
import re,sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';d=__file__.rsplit('/',1)[0]
s=open(p,encoding='utf-8').read();B=open(d+'/tcl_block.js',encoding='utf-8').read().rstrip('\n')+'\n'
s=re.sub(r'/\* ===== task TCL \(Ilja.*?/\* ===== end task TCL ===== \*/\n','',s,flags=re.S)
a='/* ===== end task AED ===== */\n';assert s.count(a)==1;s=s.replace(a,a+B,1)
open(p,'w',encoding='utf-8').write(s);print('ok')
