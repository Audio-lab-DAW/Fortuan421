#!/usr/bin/env python3
"""TRIED 7 Dec 2026, NOT APPLIED: raf_census idle (gate, Glass, 10 s): getImageData 721 -> 732 ms a second, no gain. It works (UVR.n.skip counts),
but the arrangement is drawn again every ~4 s while idle (frame0 finds dirty set), so most copies still happen. Next idea: drop the read-back
hash itself (draw the strip GPU to GPU and let the flat upload), measured; or find what sets dirty every few seconds while idle.
Task API row 26a (7 Dec 2026, 'idle means idle'): lane O's ruler copy for the glass (uvRPaint) copied the arrangement's ruler strip and read
all of its pixels back (getImageData, a GPU read-back) at least once a second while idle, only to find out whether it changed. A marked block
right after lane O's block (inside the same scope: the app's functions are block-scoped there, so a wrapper placed after the script's
big block would never be called) now lets it copy only after the arrangement was drawn again or the ruler's signature changed, with a safety
copy every 10 s. Lane O's code is unchanged. Re-runnable: python3 tools/perf/api/api26a.py [repo root]"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html'); s = open(f, encoding='utf-8').read()
if 'task API 26a' in s: print('already in'); sys.exit(0)
assert 'apiArrN' not in s
a = "/* ===== end of lane O UV H28 part 2 ===== */\n"
assert s.count(a) == 1, 'anchor'
s = s.replace(a, a + """/* ===== task API 26a (7 Dec 2026, speed row 26 'idle means idle', tools/perf/api/api26a.py): lane O's ruler copy for the glass (uvRPaint)
   read the whole ruler strip back from the GPU (getImageData) at least once a second while idle to see whether it changed; now it copies only
   after the arrangement was drawn again or the ruler's signature changed, plus a safety copy every 10 s. Lane O's code is unchanged. ===== */
let apiArrN=0;
try{const _d=drawArr;drawArr=function(){apiArrN++;return _d.apply(this,arguments)}}catch(e){console.error('task API 26a',e)}
try{const _p=uvRPaint;let seenN=-1,seenSig=null,seenT=0;uvRPaint=function(){const now=performance.now();
  if(UVR.cv&&apiArrN===seenN&&UVR.sig===seenSig&&now-seenT<10000){UVR.want=false;UVR.t=now;UVR.n.skip=(UVR.n.skip||0)+1;return}
  seenN=apiArrN;seenSig=UVR.sig;seenT=now;return _p.apply(this,arguments)}}catch(e){console.error('task API 26a',e)}
/* ===== end task API 26a ===== */
""", 1)
open(f, 'w', encoding='utf-8').write(s); print('ok')
