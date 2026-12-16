# task WFX stage 26: resting wave shows the hits. Usage: python3 tools/edits/wfx/wfx26_edit.py index.html
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx26_block.js'),encoding='utf-8').read()
if 'task WFX stage 26 (Ilja' not in s:
  a="/* ===== end task WFX stage 25 ===== */\n";assert s.count(a)==1;s=s.replace(a,a+blk)
open(p,'w',encoding='utf-8').write(s);print('ok')
