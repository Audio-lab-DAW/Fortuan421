# task WFX stage 13: Quantize setting with Amount, grid lines, no hit ticks. Usage: python3 tools/edits/wfx/wfx13_edit.py index.html
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx13_block.js'),encoding='utf-8').read()
if 'task WFX stage 13 (Ilja' not in s:
  a="/* task WFX stage 7 (Ilja 15 Dec 2026, 20:56-21:11";assert s.count(a)==1;s=s.replace(a,blk+a)
a="if(hp||WZ.hsel.size||(!act&&WQ.zone==='bot')){const H=wzSugBeats(c);";b="if(UI.wfxTicks===true&&(hp||WZ.hsel.size||(!act&&WQ.zone==='bot'))){const H=wzSugBeats(c);"
if b not in s:
  assert s.count(a)==1;s=s.replace(a,b)
open(p,'w',encoding='utf-8').write(s);print('ok')
