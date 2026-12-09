#!/usr/bin/env python3
"""Task MPS (9 Dec 2026): the loudness map stays calm while a Push or MIDI knob turns. Re-run on a fresh index.html after git pull --rebase."""
import sys
P = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(P, encoding='utf-8').read()
if 'task MPS' in s:
    print('already applied'); sys.exit(0)
def rep(old, new, count=1):
    global s
    n = s.count(old)
    if n != count:
        sys.exit('anchor found %d times (want %d): %r' % (n, count, old[:90]))
    s = s.replace(old, new)
# 1) a measured cell that an edit made out of date (st 3) is drawn at full strength, not dimmed: no dim/bright blinking on every knob move
rep("if(D.st[i]===2)meas=true", "if(D.st[i]>=2)meas=true", 4)
# the glass copy's fingerprint counts measured cells the same way, so an edit alone does not rebuild the copy
rep("if(D.st[i]===2)m++", "if(D.st[i]>=2)m++", 1)
# 2) no percentage in the lane's state text
rep("g.fillText(' · updating '+Math.min(99,Math.floor((nch-todo)/nch*100))+' %',x,y+11)", "g.fillText(' · updating',x,y+11)", 1)
# 3) measuring waits until the knob has settled
ANCHOR = "const MAPCH=16,MAPPRE=1;"
BLOCK = r"""/* ===== task MPS (9 Dec 2026, the user: turning a Push knob such as a release made the loudness map update all the time and blink under the clips;
   "I want it to look seamless and fluid"): a controller knob or fader (Push, learned MIDI; AQO.g is stamped by ctlIn and p1bCc) counts as hands on
   the song like a mouse drag: the map follows the move with its instant estimate and measures only once the knob has rested for 0.6 s.
   Out-of-date cells keep full strength (no dimming), and the state text says "updating" without a percentage. ===== */
const MPS={rest:600};
const mpsKnob=()=>{const g=typeof AQO==='object'&&AQO?AQO.g:-1e9;return performance.now()-g<MPS.rest};
{const _h=mpqHands;mpqHands=function(){return mpsKnob()||_h.apply(this,arguments)}}
{const _s=mapSchedule;mapSchedule=function(ms){if(mpsKnob()){const k=performance.now()-AQO.g;ms=Math.max(ms||150,MPS.rest+50-k)}return _s.call(this,ms)}}
/* ===== end of task MPS ===== */
"""
rep(ANCHOR, ANCHOR + "\n" + BLOCK.rstrip('\n'), 1)
open(P, 'w', encoding='utf-8').write(s)
print('applied')
