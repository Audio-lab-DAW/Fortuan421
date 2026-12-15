# task WFX stage 7 (Ilja 15 Dec 2026): warp on repeated clips (docs/warp/warp-repeats-audit.md) + the warped track taller on opening.
# Usage: python3 tools/edits/wfx/wfx7_edit.py index.html   (idempotent; the block sits before task DCR's block)
import sys,os;p=sys.argv[1];s=open(p,encoding='utf-8').read()
def rep(a,b):
  global s
  if b in s:return
  assert s.count(a)==1,a[:80];s=s.replace(a,b)
# CRP: the copy a repeat is drawn from knows its clip (C1)
rep("if(pl){k.name='';delete k.link}k._crp=e;","if(pl){k.name='';delete k.link}k._crp=e;k._of=c;/* task WFX 7 */")
# base drawClip: the open clip drawn through a repeat copy gets no plain marker hairlines
rep("if(!(WZ.on&&WZ.c===c))for(let i=1;i<P.length-1;i++)","if(!(WZ.on&&(WZ.c===c||c._of===WZ.c)))for(let i=1;i<P.length-1;i++)")
# the fast drag redraw covers the chain
rep("/* stage 3: only the clip's box */const G=WZ.G,","/* stage 3: only the clip's box */const G=(typeof wraFastG==='function'&&wraFastG())||WZ.G,")
rep("g.rect(Math.max(G.x-2,WZ.xa),Math.max(G.y-2,AY),Math.min(G.w+4,WZ.xb-Math.max(G.x-2,WZ.xa)),G.h+4)","g.rect(Math.max(G.x-2,G.wa||WZ.xa),Math.max(G.y-2,AY),Math.min(G.w+4,(G.wb||WZ.xb)-Math.max(G.x-2,G.wa||WZ.xa)),G.h+4)")
# C4: one running and one waiting render per unit
rep("if(typeof WFX==='object'&&UI.wfxX!==false&&wfxRunning(c.id)){WFX.wait.add(c.id);return}","if(typeof WFX==='object'&&UI.wfxX!==false&&wfxRunning(wfxU(c))){WFX.wait.add(wfxU(c));return}")
rep("if(typeof WFX==='object')WFX.run.set(c.id,{id,t:performance.now()});","if(typeof WFX==='object'){const u=wfxU(c);WFX.run.set(u,{id,t:performance.now()});WFX.ru.set(id,u)}")
rep("function wfxDone(d){const r=d.cid!=null&&WFX.run.get(d.cid);if(r&&r.id===d.id){WFX.run.delete(d.cid);if(WFX.wait.delete(d.cid)){const c=wfxClip(d.cid);",
    "function wfxDone(d){const u=WFX.ru.get(d.id)||d.cid;WFX.ru.delete(d.id);const r=u!=null&&WFX.run.get(u);if(r&&r.id===d.id){WFX.run.delete(u);if(WFX.wait.delete(u)){const c=wfxUClip(u);")
# 6: the open warp clip is a linked-copy candidate at once
rep("const lkCands=()=>{const a=[],add=id=>{const f=id&&findClip(id);if(f&&f.c.link&&!a.includes(f.c))a.push(f.c)};add(selC);",
    "const lkCands=()=>{const a=[],add=id=>{const f=id&&findClip(id);if(f&&f.c.link&&!a.includes(f.c))a.push(f.c)};try{if(typeof WZ==='object'&&WZ.on&&WZ.c)add(WZ.c.id)}catch(e){}add(selC);")
# taller track on opening (stays while working)
rep("const i=wzTrackOf(c);WFX.th=i>=0?lgzTh(i):V.th}","const i=wzTrackOf(c);WFX.th=wfxTallH(i>=0?lgzTh(i):V.th)}")
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx7_block.js'),encoding='utf-8').read()
if 'function wrpUnit(c)' not in s:
  a="/* task DCR (13 Dec 2026, Ilja): double-click";assert s.count(a)==1;s=s.replace(a,blk+a)
open(p,'w',encoding='utf-8').write(s);print('ok')
