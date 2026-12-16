# task WFX stage 20: hit markers follow the slider down in linked groups. Usage: python3 tools/edits/wfx/wfx15_edit.py index.html
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx20_block.js'),encoding='utf-8').read()
if 'task WFX stage 20 (Ilja' not in s:
  a="/* task WFX stage 7 (Ilja 15 Dec 2026, 20:56-21:11";assert s.count(a)==1;s=s.replace(a,blk+a)
a="g.fillStyle=isBar(b)?'rgba(255,255,255,.3)':on(b,1)?'rgba(255,255,255,.2)':'rgba(255,255,255,.13)'";b="g.fillStyle=(WFX.gridCol||['rgba(255,255,255,.13)','rgba(255,255,255,.2)','rgba(255,255,255,.3)'])[isBar(b)?2:on(b,1)?1:0]"
if b not in s:
  assert s.count(a)==1;s=s.replace(a,b)
open(p,'w',encoding='utf-8').write(s);print('ok')
