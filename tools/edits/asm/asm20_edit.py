# task ASM20 (13 Dec 2026): range switch keeps the edit only on the new range; per-clip stash when picking another clip. Idempotent.
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else os.path.join(os.path.dirname(__file__),'..','..','..')
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'asm20_block.js'),encoding='utf-8').read()
def rep(a,b):
  global s
  if b in s:return
  assert s.count(a)==1,('anchor',a[:80],s.count(a));s=s.replace(a,b)
rep("o.push({k:'clip',n:'Clip',a:W.ec.start,b:W.ec.start+W.ec.len})","o.push({k:'clip',n:'Clip',id:W.ec.id,a:W.ec.start,b:W.ec.start+W.ec.len})")
rep("if(c)o.push({k:'clip',n:'Clip',a:c.start,b:c.start+c.len})","if(c)o.push({k:'clip',n:'Clip',id:c.id,a:c.start,b:c.start+c.len})")
rep("if(W.rk==='bars'){const pk=pos+'|'+selC;if(W.phk===undefined)W.phk=pk;else if(W.phk!==pk){W.phk=pk;if(W.base)asmFree();asmRender()}}","{const pk=pos+'|'+selC;if(W.phk===undefined)W.phk=pk;else if(W.phk!==pk){W.phk=pk;asm20Sel(W)}}")
if '/* ===== task ASM20 ' not in s:
  a="window.ASM_T={fit:asmFit,";assert s.count(a)==1;s=s.replace(a,blk+a)
open(p,'w',encoding='utf-8').write(s);print('ok')
