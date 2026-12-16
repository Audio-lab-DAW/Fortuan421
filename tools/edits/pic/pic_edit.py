# task PIC: inserts the block after "end task DCR" and the css after the #pr.float rule. Re-runnable.
import re,sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';d=__file__.rsplit('/',1)[0]
s=open(p,encoding='utf-8').read();B=open(d+'/pic_block.js',encoding='utf-8').read().rstrip('\n')+'\n';C=open(d+'/pic.css',encoding='utf-8').read().rstrip('\n')+'\n'
s=re.sub(r'/\* ===== task PIC \(Ilja.*?/\* ===== end task PIC ===== \*/\n','',s,flags=re.S)
s=re.sub(r'/\* task PIC: the piano roll on the clip\'s row \*/\n(?:.*\n)*?#picBack svg\{[^\n]*\n','',s)
a='/* ===== end task DCR ===== */\n';assert s.count(a)==1;s=s.replace(a,a+B,1)
c=re.search(r'#pr\.float\{overflow:visible!important[^\n]*\n',s);assert c;s=s[:c.end()]+C+s[c.end():]
open(p,'w',encoding='utf-8').write(s);print('ok')
