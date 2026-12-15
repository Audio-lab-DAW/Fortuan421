# task WFX stage 9: hit markers follow the Hit sensitivity after Markers on hits / Make markers on all. Usage: python3 tools/edits/wfx/wfx9_edit.py index.html
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx9_block.js'),encoding='utf-8').read()
if 'task WFX stage 9 (Ilja' not in s:
  a="/* task WFX stage 7 (Ilja 15 Dec 2026, 20:56-21:11";assert s.count(a)==1;s=s.replace(a,blk+a)
a='<button type="button" data-a="all">Make markers on all</button><button type="button" data-a="x" aria-label="Close">✕</button><small>Double-click a line at the bottom (or a picked group) to make markers. Drag along the bottom rail to pick several.</small>'
b='<button type="button" data-a="x" aria-label="Close">✕</button>'
if a in s:s=s.replace(a,b)
assert b in s
open(p,'w',encoding='utf-8').write(s);print('ok')
