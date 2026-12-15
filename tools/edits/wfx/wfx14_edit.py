# task WFX stage 14: live hit markers while sliding Sensitivity, grid follows Snap. Usage: python3 tools/edits/wfx/wfx14_edit.py index.html
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx14_block.js'),encoding='utf-8').read()
if 'task WFX stage 14 (Ilja' not in s:
  a="/* task WFX stage 7 (Ilja 15 Dec 2026, 20:56-21:11";assert s.count(a)==1;s=s.replace(a,blk+a)
a="if(gq&&UI.wfxX!==false&&gq*V.ppb>=4){";b="if(gq&&UI.wfxX===false&&gq*V.ppb>=4){/* stage 14 draws this grid */"
if b not in s:
  assert s.count(a)==1;s=s.replace(a,b)
a="if(q.hf&&Math.abs(q.b-q.hb)<1e-6)P.splice(i,1)";b="if(q.hf&&Math.abs(q.b-q.hb)<.03)P.splice(i,1)"
if b not in s:
  assert s.count(a)==1;s=s.replace(a,b)
open(p,'w',encoding='utf-8').write(s);print('ok')
