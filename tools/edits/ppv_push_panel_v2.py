# task PPV (Ilja, 10 Dec 2026): the Push panel redone as a small Push with a visual arpeggiator (replaces the P1P block's body).
# python3 tools/edits/ppv_push_panel_v2.py index.html   (re-runnable after a rebase: stops if already there; needs task P1P)
import sys,os
p=sys.argv[1];s=open(p,encoding='utf-8').read()
if 'task PPV (Ilja' in s: print('already there');sys.exit(0)
a0="\n/* task P1P (Ilja, 10 Dec 2026): when a Push 1 is connected"
end="setTimeout(()=>{try{p1pBtn()}catch(e){}},0);\n"
assert s.count(a0)==1,'P1P block'
a=s.index(a0);e=s.index(end,a)+len(end)
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'ppv_block.js'),encoding='utf-8').read()
s=s[:a]+blk+s[e:]
open(p,'w',encoding='utf-8').write(s);print('ok')
