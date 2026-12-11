# task PPV (Ilja, 10 Dec 2026): the Push panel as a small Push with a visual arpeggiator. Puts tools/edits/ppv_block.js in place of the
# P1P block (from its first comment line to its last line). Re-runnable: stops when the file already holds the same block. Needs task P1P.
# python3 tools/edits/ppv_push_panel_v2.py index.html
import sys,os
p=sys.argv[1];s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'ppv_block.js'),encoding='utf-8').read()
if blk in s: print('already there');sys.exit(0)
a0="\n/* task P1P (Ilja, 10 Dec 2026): when a Push 1 is connected"
end="setTimeout(()=>{try{p1pBtn()}catch(e){}},0);\n"
assert s.count(a0)==1,'P1P block'
a=s.index(a0);e=s.index(end,a)+len(end)
# v1.148 had the PCH section after the end line: take it along
if s.startswith('/* ===== task PCH',e): k='return _l.call(this,d,i,txt)}}\n';e=s.index(k,e)+len(k)
s=s[:a]+blk+s[e:]
open(p,'w',encoding='utf-8').write(s);print('ok')
