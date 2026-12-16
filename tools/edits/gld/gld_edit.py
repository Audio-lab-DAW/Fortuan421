# task GLD: inserts the block after "end task CLV" and routes the FT-F14a note drawing to gldDraw. Re-runnable.
import re,sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';d=__file__.rsplit('/',1)[0]
s=open(p,encoding='utf-8').read();B=open(d+'/gld_block.js',encoding='utf-8').read().rstrip('\n')+'\n'
s=re.sub(r'/\* ===== task GLD \(Ilja.*?/\* ===== end task GLD ===== \*/\n','',s,flags=re.S)
a='/* ===== end task CLV ===== */\n';assert s.count(a)==1;s=s.replace(a,a+B,1)
o="if(o&&o.c.notes.some(ftxHas)){const{g,w,h}=fit(prc),gh=h-VELH;g.save();"
n="if(o&&o.c.notes.some(ftxHas)&&gldOn()){const{g,w,h}=fit(prc);GLD_HOOKS.draw(o,g,w,h-VELH)}else if(o&&o.c.notes.some(ftxHas)){const{g,w,h}=fit(prc),gh=h-VELH;g.save();"
if n not in s:
  assert s.count(o)==1,o;s=s.replace(o,n,1)
open(p,'w',encoding='utf-8').write(s);print('ok')
