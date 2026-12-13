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
# 1b. on the clip being warped, normal clip extras step back (v1.347): gain badge, bar count, edge signs, fade dots, gain square
rep("if(G.bh>=26){const gl=","if(G.bh>=26&&!wqH()/* task WQ */){const gl=")
rep("g.globalAlpha=.6;if(room)g.fillText(meta,G.x+G.w-mw-7,by-.5);","g.globalAlpha=.6;if(room&&!wqH()/* task WQ */)g.fillText(meta,G.x+G.w-mw-7,by-.5);")
rep("const vw=G.x+G.w-lx;if(vw>tw+mw+30){g.fillStyle=ht===","const vw=G.x+G.w-lx;if(vw>tw+mw+30&&!wqH()/* task WQ */){g.fillStyle=ht===")
rep("const mw=g.measureText(meta).width;if(vw>tw+mw+30&&!c._crp){g.globalAlpha=.62;","const mw=g.measureText(meta).width;if(vw>tw+mw+30&&!c._crp&&!wqH()/* task WQ */){g.globalAlpha=.62;")
rep("if(c.id===hovC||(c._crp&&c._crp.ch.hov))chlEdges(g,c,G)","if((c.id===hovC||(c._crp&&c._crp.ch.hov))&&!wqH()/* task WQ */)chlEdges(g,c,G)")
rep("function chlFadeH(g,G,fi,fo,tri){if(!chlOn())","function chlFadeH(g,G,fi,fo,tri){if(wqH())return;/* task WQ */if(!chlOn())")
rep("const gy=gainY(G,c.gain||0);g.fillRect(G.x+G.w/2-3.5,gy-3.5,7,7);","const gy=gainY(G,c.gain||0);if(!wqH()/* task WQ */)g.fillRect(G.x+G.w/2-3.5,gy-3.5,7,7);")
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
