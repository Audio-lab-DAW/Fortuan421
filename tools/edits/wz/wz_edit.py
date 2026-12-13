#!/usr/bin/env python3
"""Task WZ (13 Dec 2026): warp right in the arrangement (Warp tool + magnifier). Re-runnable.
python3 tools/edits/wz/wz_edit.py index.html [version]"""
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
# 1. a dragged warp marker asks the magnifier's Snap menu where to land (unchanged when the magnifier is closed)
rep("const nb=clamp((UI.wrpX!==false?snapA(b,e.altKey)-og:snapA(b,e.altKey)),P[i-1].b+.001,P[i+1].b-.001)",
    "const nb=clamp(wzSnapB(c,b,e,og)/* task WZ */,P[i-1].b+.001,P[i+1].b-.001)")
# 1b. a dragged marker that is one of several picked markers moves them all (task WZ, Ilja 13 Dec 19:59)
rep("else{const nb=clamp(wzSnapB(c,b,e,og)/* task WZ */,P[i-1].b+.001,P[i+1].b-.001);P[i].b=nb}}",
    "else if(!wzGroup(c,P,i,b,e,og)){const nb=clamp(wzSnapB(c,b,e,og)/* task WZ */,P[i-1].b+.001,P[i+1].b-.001);P[i].b=nb}}")
# 1c. warped clips show where the markers are as quiet see-through grey lines instead of yellow diamonds (task WZ, Ilja 13 Dec 20:09)
rep("for(let i=0;i<P.length;i++){const mx=G.x+(P[i].b-c.off)*V.ppb;if(mx<G.x-6||mx>G.x+G.w+6)continue;const end=i===0||i===P.length-1;g.fillStyle=end?'rgba(255,255,255,.55)':'#ffd27a';g.beginPath();g.moveTo(mx,yb-4.5);g.lineTo(mx+4,yb);g.lineTo(mx,yb+4.5);g.lineTo(mx-4,yb);g.closePath();g.fill()}",
    "if(!(WZ.on&&WZ.c===c))for(let i=1;i<P.length-1;i++){const mx=Math.round(G.x+(P[i].b-c.off)*V.ppb);if(mx<G.x||mx>G.x+G.w)continue;g.fillStyle='rgba(220,224,232,.16)';g.fillRect(mx,G.by,1,G.y+G.h-G.by);g.fillStyle='rgba(220,224,232,.5)';g.fillRect(mx-.5,yb-4,2,8)}/* task WZ */")
# 2. the block, at the end of the app's main block
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wz_block.js'),encoding='utf-8').read().replace('vVERSION','v'+ver)
END='/* ===== end task WZ ===== */\n'
m=re.search(r'/\* v[0-9.?]+ \(task WZ, Ilja 13 Dec 2026\)',s)
if m:
    s=s[:m.start()]+blk+s[s.index(END)+len(END):]
else:
    anchor="\n}\n\n{const u=document.querySelector('#bUndo')"
    if s.count(anchor)!=1: raise SystemExit('block anchor')
    s=s.replace(anchor,"\n"+blk+anchor[1:])
open(p,'w',encoding='utf-8').write(s)
print('ok')
