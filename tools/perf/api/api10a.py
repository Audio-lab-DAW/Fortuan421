#!/usr/bin/env python3
"""Task API row 10 (7 Dec 2026, approved by the user 01:53: "you can redo it 60 times a second"): the Map strip's analyser views
(stereo dots, levels, spectrum ...; lfMvFrame) drew every second screen frame: 120 a second on the user's 240 Hz screen. Now at most
about 60 a second (never more often than before: 60 Hz screens keep 30, 144 Hz keep 72). The song wave keeps its own every-frame
scroll (the 6 Dec live fix and task PR2), and any change (LFMV.t=0) still draws at once.
Re-runnable: python3 tools/perf/api/api10a.py [repo root]"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html'); s = open(f, encoding='utf-8').read()
if 'task API 10a' in s: print('already in'); sys.exit(0)
anc = "  const{g,w,h}=fit(LFSG.cv);if(w>=6&&h>=6)lfSgDraw(g,w,h,LFSG.lst)}}catch(e){}return r}}\n"
assert s.count(anc) == 1, 'anchor'
new = anc + ("/* task API 10a (speed row 10, the user's yes 7 Dec 01:53): the Map strip's views draw at most ~60 a second (was every second frame,\n"
 "   120 at 240 Hz); a frame under 13 ms after the last draw is a rest frame (the wave above still scrolls every frame). */\n"
 "{const _a=lfMvTick;lfMvTick=function(now){try{if(typeof now==='number'&&LFMV.t&&now-LFMV.t<13&&!(LFMV.force>0))LFMV.sk=0}catch(e){}const t0=LFMV.t,r=_a.apply(this,arguments);if(LFMV.t!==t0)API10.n++;return r};try{Object.defineProperty(lfMvTick,'name',{value:'lfMvTick'})}catch(e){}\n"
 " /* for tools/ui-tests/taskAPI_10a.py: draws counted, a tick by hand, a change, the strip's state */\n"
 " window.API10={n:0,tick:t=>lfMvTick(t),kick:()=>{LFMV.t=0},on:()=>LFMV.on}}\n")
s = s.replace(anc, new, 1)
open(f, 'w', encoding='utf-8').write(s); print('ok')
