#!/usr/bin/env python3
"""Task API row 26b (7 Dec 2026, speed row 26 'idle means idle'): lane O's ruler copy for the glass (uvRPaint) copied the
arrangement's ruler strip into a CPU canvas (willReadFrequently) and read all of its pixels back (getImageData) at least once a
second while idle, only to hash them. Every read-back waits for the graphics card. Now (marked block right after lane O's block,
lane O's code unchanged): the copy stays on the graphics card (no willReadFrequently, no getImageData), and it is made again
only when the arrangement was drawn again, the ruler's signature changed or the size changed; then the glass gets a new version.
Re-runnable: python3 tools/perf/api/api26b.py [repo root]"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html'); s = open(f, encoding='utf-8').read()
if 'task API 26b' in s: print('already in'); sys.exit(0)
assert 'apiArrN' not in s
a = "/* ===== end of lane O UV H28 part 2 ===== */\n"
assert s.count(a) == 1, 'anchor'
assert s.count('function uvRPaint(){UVR.want=false;') == 1, 'uvRPaint changed'
s = s.replace(a, a + """/* ===== task API 26b (7 Dec 2026, speed row 26 'idle means idle', tools/perf/api/api26b.py): the ruler copy for the glass stays on the
   graphics card (no pixel read-back to hash it, which waited for the GPU at least once a second while idle); it is made again only when the
   arrangement was drawn again, the ruler's signature or its size changed (and once every 10 s for safety). Lane O's code is unchanged. ===== */
let apiArrN=0;
try{const _d=drawArr;drawArr=function(ph){/* a playhead-only frame on the playhead's own layer leaves the canvas alone (as lane O's tiles read it) */
  const f0=ph&&typeof PHL==='object'?PHL.n.fast:-1,r=_d.apply(this,arguments);if(!ph||typeof PHL!=='object'||PHL.n.fast===f0)apiArrN++;return r}}catch(e){console.error('task API 26b',e)}
uvRPaint=function(){UVR.want=false;const R=UVR.R,S0=UVR.src;if(!R||!S0)return;const t0=performance.now(),w=Math.max(2,Math.ceil(R[2]*UVR.s)),h=Math.max(2,Math.ceil(R[3]*UVR.s)),k=S0.join(',');
  let cv=UVR.cv;if(cv&&cv.width===w&&cv.height===h&&UVR.apiN===apiArrN&&UVR.apiSig===UVR.sig&&UVR.apiK===k&&t0-(UVR.apiT||0)<10000){UVR.t=t0;UVR.n.skip=(UVR.n.skip||0)+1;return}
  if(!cv||!UVR.apiCv){cv=UVR.cv=document.createElement('canvas');UVR.g=cv.getContext('2d');UVR.apiCv=cv}if(cv.width!==w||cv.height!==h){cv.width=w;cv.height=h}
  const g=UVR.g;g.clearRect(0,0,w,h);try{g.drawImage(arr,S0[0],S0[1],S0[2],S0[3],0,0,w,h)}catch(e){}
  UVR.apiN=apiArrN;UVR.apiSig=UVR.sig;UVR.apiK=k;UVR.apiT=t0;UVR.ver++;UVR.t=t0;UVR.n.paint++;UVR.n.ms=+(UVR.n.ms+performance.now()-t0).toFixed(2)};
{const _a=uvPAfter;uvPAfter=function(){const r=_a.apply(this,arguments);if(!UVR.cv)UVR.apiCv=null;return r}}
/* ===== end task API 26b ===== */
""", 1)
open(f, 'w', encoding='utf-8').write(s); print('ok')
