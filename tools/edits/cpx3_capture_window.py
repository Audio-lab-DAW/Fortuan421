"""task CPX 3 (11 Dec 2026): Capture window redo + tiered sound buffer up to 5 minutes. Run from the repo root."""
import os,re
D=os.path.dirname(__file__);H='index.html';s=open(H,encoding='utf-8').read()
if 'task CPX 3 (Ilja' in s: raise SystemExit('already applied')
i=s.index("const RWL=`");j=s.index("`;",i)
rwl=open(os.path.join(D,'cpx3_rwl.js'),encoding='utf-8').read().strip()
assert '`' not in rwl and '${' not in rwl
s=s[:i]+"const RWL=`"+rwl+s[j:]
R=[("['buf','Sound buffer keeps',[[30,'30 seconds'],[60,'60 seconds'],[120,'120 seconds']],60]","['buf','Sound buffer keeps',[[30,'30 seconds'],[60,'1 minute'],[120,'2 minutes'],[180,'3 minutes'],[300,'5 minutes']],60]"),
   ("{head:'Sound buffer keeps'},...[30,60,120].map(v=>({label:v+' seconds',","{head:'Sound buffer keeps'},...[30,60,120,180,300].map(v=>({label:v<60?v+' seconds':v/60+' minute'+(v>60?'s':''),")]
for a,b in R:
  assert s.count(a)==1,a[:50]; s=s.replace(a,b)
blk=open(os.path.join(D,'cpx3_block.js'),encoding='utf-8').read()
anchor="document.addEventListener('keydown',e=>{if((e.metaKey||e.ctrlKey)&&e.shiftKey&&(e.key==='c'||e.key==='C')"
assert s.count(anchor)==1; s=s.replace(anchor,blk+anchor)
open(H,'w',encoding='utf-8').write(s);print('ok')
