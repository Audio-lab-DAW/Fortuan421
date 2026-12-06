#!/usr/bin/env python3
"""Task PA 7: Lead and Edge follow get what Center and Stay got in PA 1a and PA 6.
(a) paFollowMoves() also answers true for Lead, and for Edge while it is chasing the playhead (PAFX.chase, set by frame0):
    while the view follows, the scroll tiles prepare nothing and keep no whole-canvas copy (uvKeep), as for Center/Stay.
(b) Edge follow's chase (the view eases after the playhead once it passes 80 % of the width) moved V.x by a fraction of a
    pixel every frame, so every frame was a full arrangement draw. Now the true view is kept in PAFX.ex and moved by the same
    easing; the drawn view goes through paFollowX (stays put within 1.5 device px, the canvas moved by the rest with the
    SUBPX transform), exactly like Center/Lead/Stay since PA 6. Content sits where it sat before; only the redraws are fewer.
    A view moved by anything else (scroll, zoom, seek) restarts the true view from it.
Re-runnable:  python3 tools/perf/pa/pa7.py [repo root]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PA 7)' in s:
    print('already in'); sys.exit(0)

a = "function paFollowMoves(){return!!(play.on&&UI.follow&&(UI.followMode==='center'||UI.followMode==='stay'))}"
assert s.count(a) == 1, 'anchor paFollowMoves'
s = s.replace(a, "function paFollowMoves(){return!!(play.on&&UI.follow&&(UI.followMode==='center'||UI.followMode==='stay'||UI.followMode==='lead'||(UI.followMode==='edge'&&PAFX.chase)))}/* (task PA 7) Lead and a chasing Edge too */", 1)

a = "const PAFX={h:1.5,nx:NaN,keep:0,step:0};"
assert s.count(a) == 1, 'anchor PAFX'
s = s.replace(a, "const PAFX={h:1.5,nx:NaN,keep:0,step:0,ex:NaN,chase:0};/* ex, chase: task PA 7 (Edge follow's true view) */", 1)

a = ("else if(UI.followMode==='edge'){if(b>V.x+vis*.8){V.x+=Math.min((b-(V.x+vis*.8)),vis*.02+ (b-(V.x+vis*.8))*.15);clampV()}"
     "else if(b<V.x){V.x=b-vis*.05;clampV()}}")
assert s.count(a) == 1, 'anchor edge follow'
s = s.replace(a,
  "else if(UI.followMode==='edge'){/* (task PA 7) the same easing on the true view PAFX.ex; the drawn view through paFollowX */"
  "let ex=V.x===PAFX.nx&&isFinite(PAFX.ex)?PAFX.ex:V.x,mv=0;"
  "if(b>ex+vis*.8){ex+=Math.min((b-(ex+vis*.8)),vis*.02+ (b-(ex+vis*.8))*.15);mv=1}else if(b<ex){ex=b-vis*.05;mv=1}"
  "if(mv){const d=(window.devicePixelRatio||1)*ZOOM,x0=V.x;V.x=ex;clampV();ex=V.x;V.x=x0;V.x=paFollowX(ex,d);clampV();PAFX.ex=ex;SUBPX=V.x===PAFX.nx?(ex-V.x)*V.ppb:0}"
  "else if(V.x===PAFX.nx&&isFinite(PAFX.ex))SUBPX=(PAFX.ex-V.x)*V.ppb;PAFX.chase=mv}", 1)
a = "V.x=paFollowX(ex,d);clampV();SUBPX=V.x===PAFX.nx?(ex-V.x)*V.ppb:0}"
assert s.count(a) == 1, 'anchor center follow'
s = s.replace(a, "V.x=paFollowX(ex,d);clampV();SUBPX=V.x===PAFX.nx?(ex-V.x)*V.ppb:0;PAFX.ex=NaN}", 1)
a = "if(!play.on){FSTAYF=null;LFF=null}"
assert s.count(a) == 1, 'anchor stop'
s = s.replace(a, "if(!play.on){FSTAYF=null;LFF=null;PAFX.ex=NaN}", 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok')
