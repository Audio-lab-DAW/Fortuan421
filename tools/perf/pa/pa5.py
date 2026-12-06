#!/usr/bin/env python3
"""Task PA 5: the overview (the Map strip, drawMap) while the view follows the playhead.
Following moves the arrangement's view every frame, which marks the whole frame dirty, and a dirty frame redrew the Map:
mapKey() (a text key built from every clip of the song), a copy of the Map's whole kept picture, the playhead line and the
view frame, then the Map canvas went to the compositor again. At 240 Hz the Map's playhead and frame move about a quarter of
a device pixel a frame, so most of those redraws changed nothing you can see.
Now, when the frame is dirty ONLY because following moved the view (nothing else marked it: no edit, hover, selection,
analysis or resize), the Map is redrawn as soon as its playhead or view frame has moved one device pixel since its last
draw, and at least 30 times a second (as when playing without following). Any other change redraws it at once, as before.
Re-runnable:  python3 tools/perf/pa/pa5.py [repo root]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PA 5)' in s:
    print('already in'); sys.exit(0)
for nm in ('PAMAP', 'paMapSkip', 'paMapMark'):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'

# 1. helpers, right before drawMap
a = "function drawMap(phOnly){const mk=mapKey();\n"
assert s.count(a) == 1, 'anchor drawMap'
s = s.replace(a,
  "/* (task PA 5) the Map while following: PAMAP.fo is set by frame0 when the frame is dirty only because following moved the view.\n"
  "   paMapSkip(): true when such a frame can leave the Map as it is: its playhead and view frame moved under one device pixel since\n"
  "   the Map was last drawn (frame0 still draws it at least 30 times a second). paMapMark(): drawMap notes what it drew. */\n"
  "const PAMAP={fo:false,b:null,vx:0,w:0,h:0,n:0,s:0};\n"
  "function paMapMark(){PAMAP.b=curDisp();PAMAP.vx=V.x;PAMAP.w=map.width;PAMAP.h=map.height;PAMAP.n++}\n"
  "function paMapSkip(){if(!PAMAP.fo||!MAPC||PAMAP.b==null||map.width!==PAMAP.w||map.height!==PAMAP.h||!map.width)return false;\n"
  "  const d=(window.devicePixelRatio||1)*ZOOM,bpx=mapLen()/(map.width/d)/* beats per CSS pixel of the Map */,lim=bpx/d;\n"
  "  if(Math.abs(curDisp()-PAMAP.b)<lim&&Math.abs(V.x-PAMAP.vx)<lim){PAMAP.s++;return true}return false}\n"
  + a, 1)

# 2. drawMap notes each draw (both the kept-picture path and the full draw)
a = "g.setTransform(d*z,0,0,d*z,0,0);mapPH(g,w,h,mapGeom(w,h));return}"
assert s.count(a) == 1, 'anchor drawMap fast path'
s = s.replace(a, "g.setTransform(d*z,0,0,d*z,0,0);mapPH(g,w,h,mapGeom(w,h));paMapMark();return}", 1)
a = "MAPC=snapTo(map,MAPC);MAPK=mk;mapPH(g,w,h,M);\n}"
assert s.count(a) == 1, 'anchor drawMap tail'
s = s.replace(a, "MAPC=snapTo(map,MAPC);MAPK=mk;mapPH(g,w,h,M);paMapMark();\n}", 1)

# 3. frame0: remember whether the frame was dirty before following moved the view; skip the Map when only following did
a = "let phd=false;if(!play.on){FSTAYF=null;LFF=null}if(play.on){phd=true;const ox=V.x;lfFollowPre();"
assert s.count(a) == 1, 'anchor frame0 follow'
s = s.replace(a, "const paD0=dirty;/* task PA 5 */" + a, 1)
a = "const g30=now-LG30>=33;if(g30)LG30=now;"
assert s.count(a) == 1, 'anchor g30'
s = s.replace(a, a + "PAMAP.fo=!paD0;", 1)
a = "if(dirty||phd){const full=dirty;dirty=false;drawArr(!full);if(full||g30)drawMap(!full);"
assert s.count(a) == 1, 'anchor drawMap call'
s = s.replace(a, "if(dirty||phd){const full=dirty;dirty=false;drawArr(!full);if(g30||full&&!paMapSkip())drawMap(!full);", 1)

open(f, 'w', encoding='utf-8').write(s)
print('ok')
