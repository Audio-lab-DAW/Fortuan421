# task WFX stage 24: warp view works in Lightest / Extra light, Warp row counts. Usage: python3 tools/edits/wfx/wfx24_edit.py index.html
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx24_block.js'),encoding='utf-8').read()
for a,b in [("function wzOk(){return UI.wzX!==false&&!document.body.classList.contains('fxmin')}","function wzOk(){return UI.wzX!==false/* every Performance stop (task WFX 24) */}"),
            ("function wqOk(){return UI.wqX!==false&&!document.body.classList.contains('fxmin')}","function wqOk(){return UI.wqX!==false/* every Performance stop (task WFX 24) */}")]:
  if a in s:assert s.count(a)==1;s=s.replace(a,b)
if 'task WFX stage 24 (Ilja' not in s:
  a="/* ===== end task WGM ===== */\n";assert s.count(a)==1;s=s.replace(a,a+blk)
open(p,'w',encoding='utf-8').write(s);print('ok')
