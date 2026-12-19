"""task RMK: insert rmk_block.js right after the AudioLab bridge in index.html (re-runnable)."""
import os,sys
root=sys.argv[1] if len(sys.argv)>1 else os.path.join(os.path.dirname(__file__),'../../..')
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'rmk_block.js'),encoding='utf-8').read()
a=s.find('/* ===== task RMK');
if a>=0:
    e=s.index('/* end task RMK */',a)+len('/* end task RMK */\n');s=s[:a]+s[e:]
anchor='async pack(){const bl=await packProject(curP())'
i=s.index(anchor);j=s.index('\n',i)+1
s=s[:j]+blk+s[j:];open(p,'w',encoding='utf-8').write(s);print('RMK block in at char',j)
