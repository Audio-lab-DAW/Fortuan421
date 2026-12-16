# task PIC: inserts the block after "end task DCR" and the css after the #pr.float rule. Re-runnable.
import re,sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';d=__file__.rsplit('/',1)[0]
s=open(p,encoding='utf-8').read();B=open(d+'/pic_block.js',encoding='utf-8').read().rstrip('\n')+'\n';C=open(d+'/pic.css',encoding='utf-8').read().rstrip('\n')+'\n'
s=re.sub(r'/\* ===== task PIC \(Ilja.*?/\* ===== end task PIC ===== \*/\n','',s,flags=re.S)
s=re.sub(r'/\* task PIC: the piano roll on the clip\'s row \*/\n(?:.*\n)*?#picBack svg\{[^\n]*\n','',s)
a='/* ===== end task DCR ===== */\n';assert s.count(a)==1;s=s.replace(a,a+B,1)
c=re.search(r'#pr\.float\{overflow:visible!important[^\n]*\n',s);assert c;s=s[:c.end()]+C+s[c.end():]
# PIC 5: theme colour hooks in drawPR's two plain fills (lane A's code, a named hook only)
for o,n in[("  g.fillStyle='#0c0c0f';g.fillRect(0,0,w,h);\n","  g.fillStyle=typeof PIC==='object'&&PIC.on&&UI.picTheme!==false?picBg():'#0c0c0f';g.fillRect(0,0,w,h);\n"),("g.fillStyle='#0f0f12';g.fillRect(0,gh,w,VELH);","g.fillStyle=typeof PIC==='object'&&PIC.on&&UI.picTheme!==false?picBg():'#0f0f12';g.fillRect(0,gh,w,VELH);")]:
  if n not in s:
    assert s.count(o)==1,o;s=s.replace(o,n,1)
open(p,'w',encoding='utf-8').write(s);print('ok')
