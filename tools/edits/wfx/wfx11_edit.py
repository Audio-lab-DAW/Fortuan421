# task WFX stage 11: A | B button like the mixer's, A stays while editing, Reset. Usage: python3 tools/edits/wfx/wfx11_edit.py index.html
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx11_block.js'),encoding='utf-8').read()
if 'task WFX stage 11 (Ilja' not in s:
  a="/* task WFX stage 7 (Ilja 15 Dec 2026, 20:56-21:11";assert s.count(a)==1;s=s.replace(a,blk+a)
open(p,'w',encoding='utf-8').write(s);print('ok')
