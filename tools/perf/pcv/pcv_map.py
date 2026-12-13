#!/usr/bin/env python3
"""task PCV 7: while playing, the loudness map waits 2.5 s after the last edit before it
re-renders the changed pieces offline (the quick estimate still shows at once). Editing
automation while playing started a 4-6 s offline render every few edits, ~60% of a core
next to the sound engine. UI.pcvMap=false = old timing. Idempotent."""
import sys
p = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(p, encoding='utf-8').read()
TAG = '/* task PCV 7 */'
if TAG in s:
    print('pcv_map: already there'); sys.exit(0)
A = "{const _s=mapSchedule;mapSchedule=function(ms){if(mpsKnob()){"
i = s.find(A)
assert i > 0, 'anchor mapSchedule wrapper'
j = s.find('\n', i)
add = ("\n{const _s=mapSchedule;mapSchedule=function(ms){if(play.on&&UI.pcvMap!==false)ms=Math.max(ms||150,2500);"
       "return _s.call(this,ms)}}" + TAG + " /* while playing, wait for edits to settle before the offline map render */")
s = s[:j] + add + s[j:]
open(p, 'w', encoding='utf-8').write(s)
print('pcv_map: ok')
