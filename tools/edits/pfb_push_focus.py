# task PFB (Ilja, 10 Dec 2026): the Push works inside a group (a "map"): new tracks from the Push go into that group and the view scrolls to
# what was added; a blue "Push focus" box shows in the app where the Push is working.
# python3 tools/edits/pfb_push_focus.py index.html   (re-runnable after a rebase: it replaces its own older block)
import sys,re
p=sys.argv[1];s=open(p,encoding='utf-8').read()
old=re.search(r"\n/\* task PFB \(Ilja, 10 Dec 2026\).*?/\* end of task PFB \*/",s,re.S)
if old: s=s[:old.start()]+s[old.end():];print('replaced the older PFB block')
anchor="\n/* the Push 1 block on the page: the brightness sliders, grouped */"
assert s.count(anchor)==1
blk=open(__file__.replace('.py','_block.js'),encoding='utf-8').read().rstrip('\n')
s=s.replace(anchor,"\n"+blk+anchor)
open(p,'w',encoding='utf-8').write(s);print('PFB block in')
