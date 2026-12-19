"""task VSP: puts tools/edits/vsp/vsp_block.js right after task VPW's block (it wraps VRC/VPW functions), replacing an earlier copy,
and lets a hidden tab's controls give and take no light in the light engine (any element, not only dial screens).
python3 tools/edits/vsp/apply.py [index.html]"""
import sys,os
here=os.path.dirname(os.path.abspath(__file__));f=sys.argv[1] if len(sys.argv)>1 else os.path.join(here,'..','..','..','index.html')
s=open(f,encoding='utf-8').read();blk=open(os.path.join(here,'vsp_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
a=s.find('/* ===== task VSP (');END='/* ===== end task VSP ===== */\n'
if a>=0:
    b=s.index(END,a)+len(END);s=s[:a]+blk+s[b:]
else:
    V='/* ===== end task VPW ===== */\n';assert s.count(V)==1,'VPW anchor';i=s.index(V)+len(V);s=s[:i]+blk+s[i:]
# light engine: a control in a hidden tab (visibility:hidden page, e.g. Cortex's tabs) is neither a lamp nor a receiver
o="if((el.classList.contains('krwR')||el.classList.contains('krwLp'))&&el.checkVisibility&&!el.checkVisibility({visibilityProperty:true}))return null/* task KRW: a hidden tab's screens and lamps give and take no light */;"
n="if(el.checkVisibility&&!el.checkVisibility({visibilityProperty:true}))return null/* task KRW: a hidden tab's screens and lamps give and take no light; task VSP: every control, not only dial screens (Cortex tabs) */;"
if o in s: s=s.replace(o,n)
else: assert n in s,'LSP box anchor'
open(f,'w',encoding='utf-8').write(s);print('task VSP block in place')
