#!/usr/bin/env python3
"""Task CUL (14 Dec 2026, Ilja: "let's add some extra culling", all three levels approved 04:23Z).
Level 1: track header meters of rows scrolled out of view skip their page writes (bar mask, peak mark, colour, RMS veil).
The level is still read for every track (clip detection, LV), so nothing is lost; a row coming into view is written on the next frame.
UI.culX=false = old behaviour. Idempotent: python3 tools/edits/cul/cul_edit.py [index.html]"""
import sys, os
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
def rep(a, b, n=1):
    global s
    if b in s: return
    assert s.count(a) == n, (a[:80], s.count(a)); s = s.replace(a, b)

# 0. the shared "is this row near the screen" check: one IntersectionObserver, no box reads in the frame. A margin of half a screen
#    above and below keeps rows that are about to scroll in live, so they are already right when they appear.
HELP = ("/* task CUL: culling. culVis(el) = el is on screen or within half a screen of it (one shared IntersectionObserver, no layout read).\n"
        "   Unknown elements count as visible until the observer answers. A row that comes into view wakes the idle meter pass once. */\n"
        "const CUL={io:null,v:new WeakMap(),n:0};\n"
        "function culVis(el){if(UI.culX===false||!el)return true;const v=CUL.v.get(el);if(v!==undefined)return v;if(typeof IntersectionObserver!=='function')return true;\n"
        "  if(!CUL.io)CUL.io=new IntersectionObserver(es=>{let on=false;for(const e of es){CUL.v.set(e.target,e.isIntersecting);if(e.isIntersecting)on=true}if(on){try{trackMeters.z=0;inmHeaders.t=0}catch(x){}}},{rootMargin:'50% 0px 50% 0px'});\n"
        "  CUL.v.set(el,true);CUL.io.observe(el);CUL.n++;return true}\n")
A = 'const LV=new Map();\nfunction trackMeters(dt){'
if 'const CUL={io:null' not in s:
    assert s.count(A) == 1; s = s.replace(A, HELP + A)

# 1. trackMeters: read every track, write only rows near the screen
rep("for(const{h,id,bars} of trackMeters.L){const N=NODES.get(id);if(!N||!N.aL)continue;\n    [N.aL,N.aR].forEach((an,ci)=>{",
    "for(const{h,id,bars} of trackMeters.L){const N=NODES.get(id);if(!N||!N.aL)continue;const cv=culVis(h);/* task CUL */\n    [N.aL,N.aR].forEach((an,ci)=>{")
rep("const hs=ltMh(bars[ci],v);/* task LT H15 B3: half-pixel steps */if(bars[ci]&&bars[ci]._h!==hs){bars[ci]._h=hs;pr3Hb(bars[ci],hs)}\n      if(bars[ci])mPk(bars[ci],db);",
    "const hs=ltMh(bars[ci],v);/* task LT H15 B3: half-pixel steps */if(!cv){const b=bars[ci];if(b&&b._u){const n=performance.now();if(db>=b._pv||n-b._pt>mtrHold()){b._pv=db;b._pt=n}}}/* task CUL: off screen = keep the peak hold, no writes */\n      else{if(bars[ci]&&bars[ci]._h!==hs){bars[ci]._h=hs;pr3Hb(bars[ci],hs)}\n      if(bars[ci])mPk(bars[ci],db)}")
# 2. the meters' colour pass (hfdCss) and the RMS veil (inmHeaders): rows near the screen only
rep("if(hfdCss.dyn&&trackMeters.L&&trackMeters.z<3)for(const{id,bars} of trackMeters.L)for(let ci=0;ci<2;ci++){const b=bars[ci];if(!b)continue;",
    "if(hfdCss.dyn&&trackMeters.L&&trackMeters.z<3)for(const{h,id,bars} of trackMeters.L)for(let ci=0;ci<2;ci++){const b=bars[ci];if(!b||!culVis(h))continue;")
rep("for(const{id,bars} of L){const N=NODES.get(id);if(!N||!N.aL)continue;if(bars[0])INM.hdVeil(bars[0],N.aL);",
    "for(const{h,id,bars} of L){const N=NODES.get(id);if(!N||!N.aL)continue;if(culVis(h)){/* task CUL */if(bars[0])INM.hdVeil(bars[0],N.aL);")
rep("if(bars[1])INM.hdVeil(bars[1],N.aR);\n    if(id===selT){const tb=trackMeters.tb;",
    "if(bars[1])INM.hdVeil(bars[1],N.aR)}\n    if(id===selT){const tb=trackMeters.tb;")
open(P, 'w', encoding='utf-8').write(s)
print('task CUL edits applied')
