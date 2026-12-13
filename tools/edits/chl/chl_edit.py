#!/usr/bin/env python3
"""task CHL: clip corner handles (Logic style split edges, fade dot) and the glow selection. Idempotent.
Usage: python3 chl_edit.py <repo>"""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    if b in s: return
    c=s.count(a)
    if c!=n: raise SystemExit('anchor count %d != %d: %s'%(c,n,a[:80]))
    s=s.replace(a,b)
# fade triangles -> fade dots (audio and MIDI clips)
rep("tri(G.x+fi,1);tri(G.x+G.w-fo,-1)","chlFadeH(g,G,fi,fo,tri)",2)
# selection frame -> Logic-style light name strip (chlDeco also draws the hover edge hint)
rep("if(sel){const SCL=tlClipSel(col);rr(g,G.x+.75","if(chlOn())chlDeco(g,c,G,col,CR,mu,sel);if(sel&&!chlOn()){const SCL=tlClipSel(col);rr(g,G.x+.75")
# fade hit zones
rep("else if(Math.abs(x-fi)<7&&Math.abs(y-G.by-4)<7)zone='fi';else if(Math.abs(x-fo)<7&&Math.abs(y-G.by-4)<7)zone='fo';","else if(chlFz(x,y,G,fi,1))zone='fi';else if(chlFz(x,y,G,fo,-1))zone='fo';")
# fade drags keep the grab offset
rep("else if(ad.k==='fi')c.fi=clamp((x-G.x)/V.ppb,","else if(ad.k==='fi')c.fi=clamp((x-chlOff(ad,1)-G.x)/V.ppb,")
rep("else if(ad.k==='fo')c.fo=clamp((G.x+G.w-x)/V.ppb,","else if(ad.k==='fo')c.fo=clamp((G.x+G.w-x-chlOff(ad,-1))/V.ppb,")
blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'chl_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
A='/* ===== task CHL (13 Dec 2026';Z='/* ===== end of task CHL ===== */\n'
if A in s:
    i=s.index(A);j=s.index(Z,i)+len(Z);s=s[:i]+blk+s[j:]
else:
    M='/* ===== end of task CRP ===== */\n';k=s.index(M)+len(M);s=s[:k]+blk+s[k:]
open(p,'w',encoding='utf-8').write(s);print('ok')
