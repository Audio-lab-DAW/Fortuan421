#!/usr/bin/env python3
"""task CDS (15 Dec 2026): S-shaped clip fades (c.fis / c.fos) everywhere a fade is played or drawn. Idempotent.
Usage: python3 cds_edit.py <repo>. Run after cdv_edit.py. The Audio Clip device picture + warp markers live in tools/edits/cdv/cdv_block.js."""
import sys,os
root=sys.argv[1] if len(sys.argv)>1 else '.'
p=os.path.join(root,'index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    if b in s: return
    c=s.count(a)
    if c!=n: raise SystemExit('anchor count %d != %d: %s'%(c,n,a[:80]))
    s=s.replace(a,b)
# the shape: plain power curve, or (S) a raised cosine bent by the same curve exponent
rep("const fadeK=v=>Math.pow(4,-(v||0));",
    "const fadeK=v=>Math.pow(4,-(v||0));\n/* task CDS: a fade's level at u (0..1) with curve exponent k; s = S-shaped (slow start and slow end). Same formula in 421Thalamus (AClip::level) */\nfunction cdsF(u,k,s){u=u<0?0:u>1?1:u;return Math.pow(s?.5-.5*Math.cos(Math.PI*u):u,k)}")
# web player (clipChain)
rep("fv2=b=>base*Math.min(fi>0?Math.pow(clamp(b/fi,0,1),ki):1,fo>0?Math.pow(clamp((c.len-b)/fo,0,1),ko):1)",
    "fv2=b=>base*Math.min(fi>0?cdsF(b/fi,ki,c.fis):1,fo>0?cdsF((c.len-b)/fo,ko,c.fos):1)")
# fades drawn on the clip in the arrangement (fadeDraw)
def line(start,a,b):
    global s
    i=s.find(start)
    if i<0: raise SystemExit('missing line: '+start[:60])
    j=s.index('\n',i);L=s[i:j]
    if b in L and a not in L: return
    if a not in L: raise SystemExit('missing in line: '+a)
    s=s[:i]+L.replace(a,b)+s[j:]
line("  if(fi>0){const k=fadeK(c.fic);g.fillStyle='rgba(0,0,0,.3)'","Math.pow(u,k)","cdsF(u,k,c.fis)")
line("  if(fo>0){const k=fadeK(c.foc),e=G.x+G.w;g.fillStyle='rgba(0,0,0,.3)'","Math.pow(u,k)","cdsF(u,k,c.fos)")
# crossfade drawing
rep("f=a.fo?Math.pow(Math.max(0,Math.min(1,(ae-bb)/a.fo)),kO):1","f=a.fo?cdsF((ae-bb)/a.fo,kO,a.fos):1")
rep("f=b.fi?Math.pow(Math.max(0,Math.min(1,(bb-b.start)/b.fi)),kI):1","f=b.fi?cdsF((bb-b.start)/b.fi,kI,b.fis):1")
# 421Thalamus gets the shape ("si"/"so", alengine reads them in AClip::level; an older engine plays the power curve)
rep("A.ki=fadeK(c.fic)}if(c.fo>0){A.fo=sp(c.start+c.len-c.fo,c.start+c.len);A.ko=fadeK(c.foc)}",
    "A.ki=fadeK(c.fic);if(c.fis)A.si=1}if(c.fo>0){A.fo=sp(c.start+c.len-c.fo,c.start+c.len);A.ko=fadeK(c.foc);if(c.fos)A.so=1}")
# the clip's cached picture changes with the shape; double-click reset restores it too
rep("c.fi+'|'+c.fo+'|'+c.fic+'|'+c.foc+'|'","c.fi+'|'+c.fo+'|'+c.fic+'|'+c.foc+'|'+(c.fis?'S':'')+(c.fos?'S':'')+'|'")
rep("DCR.fadeKeys=['gain','fi','fo','fic','foc'];","DCR.fadeKeys=['gain','fi','fo','fic','foc','fis','fos'];")
open(p,'w',encoding='utf-8').write(s);print('ok')
