#!/usr/bin/env python3
"""Task PA 10 (wind-down item 1): the arrangement drawing skips what lies outside the area being redrawn.
When the scroll tiles (uvPrep) keep most of the picture and set a clip region (a scroll frame, or an edit with the view still),
lane A's drawArr still walked every clip on screen and drew its cached picture, all of it clipped away but the few in the
redrawn rectangles. Now uvPrep's rectangles are kept as PACR (CSS px, a margin added) while that clip is on, and drawArr's
clip loop skips a clip whose box (with a 12 px margin) touches none of them; its cached picture is marked as used so the cache
sweep keeps it. Pixels are the same: what is skipped was clipped away. PACR is null on every full draw.
Re-runnable:  python3 tools/perf/pa/pa10.py [repo root]"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PA 10)' in s:
    print('already in'); sys.exit(0)

a = "for(const c of t.clips){if(BOOTF!=null&&hashU(c.id)>=BOOTF)continue;const G=clipGeom(i,c);if(G.x>w||G.x+G.w<0)continue;drawClipC(g,t,c,G,w)}"
assert s.count(a) == 1, 'anchor drawArr clip loop'
s = s.replace(a, "for(const c of t.clips){if(BOOTF!=null&&hashU(c.id)>=BOOTF)continue;const G=clipGeom(i,c);if(G.x>w||G.x+G.w<0)continue;"
              "if(PACR&&!paVis(G.x,G.y,G.w,G.h)){const e=CLC.get(c.id);if(e)e.u=FRN;continue}/* task PA 10: clipped away anyway */drawClipC(g,t,c,G,w)}", 1)

a = "function uvUnclip(){if(UVT.clip){UVT.clip=0;arr.getContext('2d').restore()}}"
assert s.count(a) == 1, 'anchor uvUnclip'
s = s.replace(a, "function uvUnclip(){PACR=null;/* task PA 10 */if(UVT.clip){UVT.clip=0;arr.getContext('2d').restore()}}\n"
  "/* (task PA 10) the rectangles the tiles redraw, in CSS px with a margin, while their clip is on (null on a full draw): drawArr skips clips outside them */\n"
  "var PACR=null;const PACM=12;\n"
  "{const _paP=uvPrep;uvPrep=function(){PACR=null;const r=_paP.apply(this,arguments);try{const R=UVT.last&&UVT.last.rects;if(r&&UVT.clip&&R&&R.length){const D=(window.devicePixelRatio||1)*ZOOM;PACR=R.map(q=>[q[0]/D-PACM,q[1]/D-PACM,(q[0]+q[2])/D+PACM,(q[1]+q[3])/D+PACM])}}catch(e){PACR=null}return r}}\n"
  "function paVis(x,y,w,h){const R=PACR;if(!R)return true;const x1=x+w,y1=y+h;for(let i=0;i<R.length;i++){const q=R[i];if(x<q[2]&&x1>q[0]&&y<q[3]&&y1>q[1])return true}return false}", 1)

open(f, 'w', encoding='utf-8').write(s)
print('applied')
