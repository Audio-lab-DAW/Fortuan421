#!/usr/bin/env python3
"""Task WQ (13 Dec 2026): the quiet warp view ("Quiet until you reach"). Re-runnable. Run AFTER tools/edits/wz/wz_edit.py.
python3 tools/edits/wq/wq_edit.py index.html [version]"""
import sys,os,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
ver=sys.argv[2] if len(sys.argv)>2 else '?'
s=open(p,encoding='utf-8').read()
def rep(old,new,cnt=1):
    global s
    if new in s: return
    n=s.count(old)
    if n!=cnt: raise SystemExit('anchor count %d (want %d): %s'%(n,cnt,old[:90]))
    s=s.replace(old,new)
# 1. the clip being warped does not draw its own dark warp strip (hit ticks, mode label): the warp view shows those on reach (one small guard in drawClip)
rep("if(c.warp&&c.warp.on&&!c.notes&&G.bh>=24){const yb=G.y+G.h-7,P=c.warp.pts;",
    "if(c.warp&&c.warp.on&&!c.notes&&G.bh>=24&&!(typeof wqHide==='function'&&wqHide(c))/* task WQ */){const yb=G.y+G.h-7,P=c.warp.pts;")
# 2. the block, right after task WZ's block
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wq_block.js'),encoding='utf-8').read().replace('vVERSION','v'+ver)
END='/* ===== end task WQ ===== */\n'
m=re.search(r'/\* v[0-9.?]+ \(task WQ, Ilja 13 Dec 2026',s)
if m:
    s=s[:m.start()]+blk+s[s.index(END)+len(END):]
else:
    anchor='/* ===== end task WZ ===== */\n'
    if s.count(anchor)!=1: raise SystemExit('block anchor')
    s=s.replace(anchor,anchor+blk)
open(p,'w',encoding='utf-8').write(s)
print('ok')
