#!/usr/bin/env python3
"""Task PA 2: the arrangement (drawArr), the scroll tiles (uvPrep) and the overview read the heights of the top and bottom
docks (#dockT, #dockB offsetHeight) on every frame they draw, up to four reads a frame while playing. A read of offsetHeight in
the frame forces a layout whenever any other part of the page changed the DOM before it. Now the heights are kept (paDockH)
and read again only when a ResizeObserver says a dock changed size (after layout, where the read costs nothing). If the
arrangement was already drawn in that frame with the old heights, it is drawn again right there, before the frame is painted,
so no frame ever shows the old heights (today a change made after the arrangement's frame showed for one frame).
Re-runnable:  python3 tools/perf/pa/pa2.py [repo root]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PA 2)' in s:
    print('already in'); sys.exit(0)
for nm in ('paDockH', 'PADH'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
OLD = "TY=$('#dockT').offsetHeight;BY=$('#dockB').offsetHeight;"
NEW = "paDockH();/* task PA 2 */"
# 1. the helper, right before uvSig (next to paFollowMoves, task PA 1)
a = "/* task PA 1: the view follows the playhead every frame (Center, Stay): no scroll tile can be used, so none is prepared or kept */\n"
assert s.count(a) == 1, 'anchor paFollowMoves'
s = s.replace(a, "/* (task PA 2) the docks' heights (TY, BY), kept: read again only after a dock changed size (a ResizeObserver, after layout, where\n"
              "   the read costs nothing), not on every frame (reading offsetHeight in the frame forces a layout). If the arrangement was drawn in\n"
              "   this frame before the change was seen, it is drawn again right away, before the frame is painted. */\n"
              "const PADH={T:null,B:null,t:0,b:0,ok:0,f:-1,n:0,re:0};\n"
              "function paDockH(){const K=PADH;if(!K.ok||!K.T||!K.T.isConnected||!K.B||!K.B.isConnected){const T=document.getElementById('dockT'),B=document.getElementById('dockB');\n"
              "    K.t=T?T.offsetHeight:0;K.b=B?B.offsetHeight:0;K.n++;\n"
              "    if(T&&B&&typeof ResizeObserver==='function'&&(K.T!==T||K.B!==B)){if(K.ro)K.ro.disconnect();K.T=T;K.B=B;\n"
              "      K.ro=new ResizeObserver(()=>{const t=K.T.offsetHeight,b=K.B.offsetHeight;if(t===K.t&&b===K.b)return;K.t=t;K.b=b;dirty=true;\n"
              "        if(K.f===FRN){K.re++;K.f=-1;try{drawArr()}catch(e){console.warn('Fortuan PA 2',e)}}});K.ro.observe(T,{box:'border-box'});K.ro.observe(B,{box:'border-box'})}\n"
              "    K.ok=!!K.ro}\n"
              "  K.f=FRN;TY=K.t;BY=K.b}\n" + a, 1)
# 2. the three readers that run every frame: lane A's drawArr, the scroll tiles' uvPrep, the overview
for anchor, tag in (("const{g,w,h}=fit(arr);X0=UI.tracksRight?0:HDRW;" + OLD + "AY=TY+RUL+SECH+TMPH();arrW=Math.max(10,w-HDRW);laneH=Math.max(40,h-AY-BY);\n  if(!initFit&&w>HDRW+10)", 'drawArr'),
                    ("const{g,w,h}=fit(arr);X0=UI.tracksRight?0:HDRW;" + OLD + "AY=TY+RUL+SECH+TMPH();arrW=Math.max(10,w-HDRW);laneH=Math.max(40,h-AY-BY);\n  if(!initFit){UVT.why='fit'", 'uvPrep'),
                    ("OVW.w=w;OVW.h=h;" + OLD + "layoutRows();OVW.late=false;", 'overview')):
    assert s.count(anchor) == 1, 'anchor ' + tag
    s = s.replace(anchor, anchor.replace(OLD, NEW), 1)
assert s.count(OLD) == 0, 'a per-frame reader left'
open(f, 'w', encoding='utf-8').write(s)
print('PA 2 in')
