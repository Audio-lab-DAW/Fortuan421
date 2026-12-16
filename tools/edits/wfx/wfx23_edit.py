# task WFX stage 23: warp view stays open on presses beside the clip. Usage: python3 tools/edits/wfx/wfx15_edit.py index.html
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx23_block.js'),encoding='utf-8').read()
if 'task WFX stage 23 (Ilja' not in s:
  a="/* task WFX stage 7 (Ilja 15 Dec 2026, 20:56-21:11";assert s.count(a)==1;s=s.replace(a,blk+a)
open(p,'w',encoding='utf-8').write(s);print('ok')
