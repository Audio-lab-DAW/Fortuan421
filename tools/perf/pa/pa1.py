#!/usr/bin/env python3
"""Task PA 1: while the view follows the playhead in the Center or Stay mode (the view moves every frame), the scroll tiles
(lane O, UV-2a) are never used, yet the arrangement still (a) built the tiles' signature and clip list every frame and
(b) on a computer with a graphics card copied the whole arrangement canvas into the kept copy (uvKeep) every frame.
Both are skipped while that follow runs; the first scroll after it draws in full once and keeps a copy, as after any edit.
Re-runnable:  python3 tools/perf/pa/pa1.py [repo root] [version]"""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PA 1)' in s:
    print('already in'); sys.exit(0)
for nm in ('paFollowMoves',):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
# 1. the helper, right before uvSig (same condition uvPrep uses to refuse the tiles)
a = "/* what decides the whole picture, besides the view's position: any change draws in full */\nfunction uvSig(w,h){"
assert s.count(a) == 1, 'anchor uvSig'
s = s.replace(a, "/* task PA 1: the view follows the playhead every frame (Center, Stay): no scroll tile can be used, so none is prepared or kept */\n"
              "function paFollowMoves(){return!!(play.on&&UI.follow&&(UI.followMode==='center'||UI.followMode==='stay'))}\n" + a, 1)
# 2. uvPrep: refuse before the signature and the clip list are built
a = "  if(!initFit){UVT.why='fit';return null}clampV();layoutRows();\n  const D=(window.devicePixelRatio||1)*ZOOM,W=arr.width,H=arr.height,sig=uvSig(w,h)"
assert s.count(a) == 1, 'anchor uvPrep head'
s = s.replace(a, "  if(!initFit){UVT.why='fit';return null}clampV();layoutRows();\n"
              "  if(paFollowMoves()){UVT.why='follow';UVT.force=0;UVT.next=null;return null}/* task PA 1: refused below anyway; no signature, no clip list */\n"
              "  const D=(window.devicePixelRatio||1)*ZOOM,W=arr.width,H=arr.height,sig=uvSig(w,h)", 1)
# 3. the kept copy: not while the view follows every frame (the next frame cannot use it)
a = "if(mv&&!ad&&!RS&&uvShift()&&typeof PHL==='object'&&PHL.on&&!PHL.keep)uvKeep();else UVT.bbOk=''}"
assert s.count(a) == 1, 'anchor uvKeep'
s = s.replace(a, "if(mv&&!ad&&!RS&&!paFollowMoves()/* task PA 1 */&&uvShift()&&typeof PHL==='object'&&PHL.on&&!PHL.keep)uvKeep();else UVT.bbOk=''}", 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if VER:
    s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER or cur)
