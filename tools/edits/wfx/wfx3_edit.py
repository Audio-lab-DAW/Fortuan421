# task WFX stage 3: python3 tools/edits/wfx/wfx3_edit.py index.html (after wfx2_edit.py): inserts wfx3_block.js at the end of the WFX block
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
if 'task WFX stage 3' in s:print('already applied');sys.exit(0)
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx3_block.js'),encoding='utf-8').read();a="/* ===== end task WG ===== */\n";assert s.count(a)==1
i=s.index(a)+len(a);j=s.index('/* a marker just made by a press-drag on the wave',i);j=s.index('},true);\n',j)+len('},true);\n')
open(p,'w',encoding='utf-8').write(s[:j]+blk+s[j:]);print('ok')
