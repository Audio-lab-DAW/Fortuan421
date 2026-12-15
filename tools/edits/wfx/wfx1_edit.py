# task WFX stage 1 (Ilja 15 Dec 2026, warp audit PR 788): one rule keeps warp markers apart, Quantize rewritten, drag/grab fixed.
#   python3 tools/edits/wfx/wfx1_edit.py index.html
# Every edit is an exact replace that must match once; the block wfx1_block.js goes right after "/* ===== end task WG ===== */".
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html';s=open(p,encoding='utf-8').read()
if 'task WFX stage 1' in s:print('already applied');sys.exit(0)
def rep(a,b):
  global s
  n=s.count(a);assert n==1,(n,a[:120]);s=s.replace(a,b,1)

# 1. the marker under the pointer is the NEAREST one within 6 px (was the first, always the lowest of a pile)
rep("function warpMarkerAt(c,G,x){const P=c.warp.pts;for(let i=1;i<P.length-1;i++){if(Math.abs(G.x+(P[i].b-c.off)*V.ppb-x)<6)return i}return -1}",
    "function warpMarkerAt(c,G,x){const P=c.warp.pts;let k=-1,d=6;for(let i=1;i<P.length-1;i++){const e=Math.abs(G.x+(P[i].b-c.off)*V.ppb-x);if(e<d){d=e;k=i}}return k}")
# 2. a press-drag on the wave takes a marker within 8 px instead of making a new one next to it
rep("function wrpGrab(c,G,x){const P=c.warp.pts,xb=s=>G.x+(warpMap(P,s)-c.off)*V.ppb,O=WRPON.get(c.buf);let s=null,bd=6,hit=0;",
    "function wrpGrab(c,G,x){const P=c.warp.pts,xb=s=>G.x+(warpMap(P,s)-c.off)*V.ppb,O=WRPON.get(c.buf);let s=null,bd=6,hit=0;WFX.made=0;{let k=-1,d=8;for(let i=1;i<P.length-1;i++){const e=Math.abs(G.x+(P[i].b-c.off)*V.ppb-x);if(e<d){d=e;k=i}}if(k>=0)return k}/* task WFX */")
rep("let i=1;while(i<P.length-1&&P[i].s<s)i++;const q={s,b:warpMap(P,s)};if(hit)q.hit=1;P.splice(i,0,q);return i}",
    "let i=1;while(i<P.length-1&&P[i].s<s)i++;const q={s,b:warpMap(P,s)};if(hit)q.hit=1;P.splice(i,0,q);WFX.made=1;return i}")
rep("const gi=wrpGrab(ad.c,ad.G,ad.x0);if(gi<0){ad.k='none';return}ad.k='wm';ad.pt=gi}",
    "const gi=wrpGrab(ad.c,ad.G,ad.x0);if(gi<0){ad.k='none';return}ad.k='wm';ad.pt=gi;ad.wfxN=WFX.made}")
# 3. a dragged marker stops at the smallest gap before its neighbour (was 0.001 beat, under a pixel)
rep("P[i].s=clamp(ad.ws0-(b-ad.wb0)*r,P[i-1].s+.001,P[i+1].s-.001)}",
    "P[i].s=clamp(ad.ws0-(b-ad.wb0)*r,P[i-1].s+WFX.gs,P[i+1].s-WFX.gs)}")
rep("else if(!wzGroup(c,P,i,b,e,og)){const nb=clamp(wzSnapB(c,b,e,og)/* task WZ */,P[i-1].b+.001,P[i+1].b-.001);P[i].b=nb}}",
    "else if(!wzGroup(c,P,i,b,e,og)){const gg=wfxGap(c,true),nb=clamp(wzSnapB(c,b,e,og)/* task WZ */,P[i-1].b+gg,P[i+1].b-gg);P[i].b=nb}}")
# 4. right-click on a marker line removes every marker on that line (within 4 px), not one per click
rep("if(H.c){if(H.zone==='wm'){pushUndo();H.c.warp.pts.splice(H.pt,1);changed(false);return}",
    "if(H.c){if(H.zone==='wm'){pushUndo();wfxDelAt(H.c,H.G,H.pt);changed(false);return}")
# 5. Find hits / Make markers on all: the hits Find hits shows, never closer than the gap
rep("""  const P=c.warp.pts,lo=c.off,hi=c.off+c.len,ons=audioOnsets(B.buf).filter(s=>s>.01&&s<c.dur-.01);let n=0;const NP=[P[0],...P.slice(1,-1)];
  for(const s of ons){if(NP.some(q=>Math.abs(q.s-s)<.03))continue;const b=warpMap(P,s);if(b<lo-.5||b>hi+.5)continue;NP.push({s,b,hit:1});n++}NP.push(P[P.length-1]);NP.sort((a,b)=>a.s-b.s);
  for(let i=1;i<NP.length;i++)if(NP[i].b<=NP[i-1].b)NP[i].b=NP[i-1].b+.001;c.warp.pts=NP;changed(false);""",
"""  const P=c.warp.pts,lo=c.off,hi=c.off+c.len,ons=(wfxHits(c)||[]).filter(s=>s>.01&&s<c.dur-.01);let n=0;const NP=[P[0],...P.slice(1,-1)];/* task WFX: the hits Find hits shows */
  for(const s of ons){if(NP.some(q=>Math.abs(q.s-s)<.03))continue;const b=warpMap(P,s);if(b<lo-.5||b>hi+.5)continue;NP.push({s,b,hit:1});n++}NP.push(P[P.length-1]);NP.sort((a,b)=>a.s-b.s);
  c.warp.pts=NP;n-=wrpNorm(c);changed(false);""")
# 6. Quantize rewritten (see wfxQuantize in the block): one hit per grid line, from the hits Find hits shows
rep("function warpQuantize(c,grid,str){if(c.notes)return;if(!c.warp||!c.warp.on||!c.warp.pts.some(q=>q.hit))warpTransients(c,true);",
    "function warpQuantize(c,grid,str){if(c.notes)return;if(UI.wfxX!==false)return wfxQuantize(c,grid,str);if(!c.warp||!c.warp.on||!c.warp.pts.some(q=>q.hit))warpTransients(c,true);")
# 7. hand-placed marker (clip menu, normal view): never closer than the gap
rep("b=clamp(snapA(b+og,false)-og,a.b+.001,z.b-.001);const s=a.s+(z.s-a.s)*(b-a.b)/(z.b-a.b);pushUndo();",
    "const gg=wfxGap(c,true);if(z.b-a.b<2*gg)return;b=clamp(snapA(b+og,false)-og,a.b+gg,z.b-gg);const s=a.s+(z.s-a.s)*(b-a.b)/(z.b-a.b);pushUndo();")
# 8. warp view: markers on picked hits, double-click, moving several, sliding a piece
rep("let i=1;while(i<P.length-1&&P[i].s<s0)i++;const b=clamp(warpMap(P,s0),P[i-1].b+.001,P[i].b-.001);P.splice(i,0,{s:s0,b,hit:1});n++}",
    "let i=1;while(i<P.length-1&&P[i].s<s0)i++;const b=warpMap(P,s0),gg=wfxGap(c,true);if(b-P[i-1].b<gg||P[i].b-b<gg)continue;P.splice(i,0,{s:s0,b,hit:1});n++}")
rep("for(const q of P)if(Math.abs(q.s-s)<.004||Math.abs(q.b-b)<.002)return;\n  let i=1;while(i<P.length-1&&P[i].s<s)i++;const lo=P[i-1].b+.001,hi=P[i].b-.001;b=clamp(b,lo,hi);",
    "const gg=wfxGap(c,true);for(const q of P)if(Math.abs(q.s-s)<.004||Math.abs(q.b-b)<gg)return;\n  let i=1;while(i<P.length-1&&P[i].s<s)i++;const lo=P[i-1].b+gg,hi=P[i].b-gg;if(lo>hi)return;b=clamp(b,lo,hi);")
rep("if(!WZ.sel.has(prev))d=Math.max(d,O.get(prev)+.001-O.get(P[k]));if(!WZ.sel.has(next))d=Math.min(d,O.get(next)-.001-O.get(P[k]))}",
    "const gg=wfxGap(c,true);if(!WZ.sel.has(prev))d=Math.max(d,O.get(prev)+gg-O.get(P[k]));if(!WZ.sel.has(next))d=Math.min(d,O.get(next)-gg-O.get(P[k]))}")
rep("d=clamp(d,P[a-1].b+.001-L.o[0],P[z+1].b-.001-L.o[L.o.length-1]);",
    "const gg=wfxGap(c,true);d=clamp(d,P[a-1].b+gg-L.o[0],P[z+1].b-gg-L.o[L.o.length-1]);")
# 9. markers that are already piled (old projects, linked clips) are merged once a second by the existing warp check, and when the view opens
rep("function warpSync(force){if(!S||!S.tracks)return;for(const t of S.tracks)for(const c of t.clips){if(c.notes||!c.warp||!c.warp.on)continue;",
    "function warpSync(force){if(!S||!S.tracks)return;for(const t of S.tracks)for(const c of t.clips){if(c.notes||!c.warp||!c.warp.on)continue;if(UI.wfxX!==false&&!wfxBusy(c))wrpNorm(c);")
rep("function wzBegin(c){const now=wzSig(c.warp);",
    "function wzBegin(c){if(UI.wfxX!==false)wrpNorm(c);const now=wzSig(c.warp);")

blk=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'wfx1_block.js'),encoding='utf-8').read()
rep("/* ===== end task WG ===== */\n","/* ===== end task WG ===== */\n"+blk)
open(p,'w',encoding='utf-8').write(s);print('ok')
