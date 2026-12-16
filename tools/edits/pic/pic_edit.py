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
# PIC 13 (Ilja 03:53): Fold (only the rows that hold notes). Small named hooks in the piano roll's row maths (lane A's code): PR.fd = fold map
for o,n in[("const py=p=>PRUL+(127-p)*PR.rh-PR.y;","const py=p=>PRUL+(PR.fd?PR.fd.r[p]:127-p)*PR.rh-PR.y;"),
  ("const pAt=y=>clamp(127-Math.floor((y-PRUL+PR.y)/PR.rh),0,127);","const pAt=y=>PR.fd?PR.fd.p[clamp(Math.floor((y-PRUL+PR.y)/PR.rh),0,PR.fd.p.length-1)]:clamp(127-Math.floor((y-PRUL+PR.y)/PR.rh),0,127);"),
  ("const pTop=Math.min(127,127-Math.floor(PR.y/PR.rh)),pBot=Math.max(0,127-Math.ceil((PR.y+gh-PRUL)/PR.rh));","const pTop=PR.fd?127:Math.min(127,127-Math.floor(PR.y/PR.rh)),pBot=PR.fd?0:Math.max(0,127-Math.ceil((PR.y+gh-PRUL)/PR.rh));"),
  ("PR.y=clamp(PR.y,-gh*.4,Math.max(-gh*.4,128*PR.rh-gh*.6))","PR.y=clamp(PR.y,-gh*.4,Math.max(-gh*.4,(PR.fd?PR.fd.p.length:128)*PR.rh-gh*.6))"),
  ("function clampPR(){const gh=prc.clientHeight-VELH-PRUL;PR.rh=clamp(PR.rh,4,40);","function clampPR(){const gh=prc.clientHeight-VELH-PRUL;PR.rh=clamp(PR.rh,4,PR.fd?400:40);"),
  ("key=[PR.y,PR.rh,PR.scale,PR.root,H,D,pTop,pBot]","key=[PR.y,PR.rh,PR.fd?PR.fd.k:'',PR.scale,PR.root,H,D,pTop,pBot]")]:
  if n not in s:
    assert s.count(o)==1,o;s=s.replace(o,n,1)
open(p,'w',encoding='utf-8').write(s);print('ok')
