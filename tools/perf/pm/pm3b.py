#!/usr/bin/env python3
"""Task PM 3b: the rest of the mixer's ticks at rest. Re-runnable edit of index.html with asserted anchors.
python3 tools/perf/pm/pm3b.py [index.html]
Once PM 3a has put the mixer at rest (PM3A.rest: every strip silent and settled, hold time over), the ticks that run
after drawMixer still worked every second frame for pictures and read-outs that cannot change:
- mxsTick walked every strip (w9VOf searches the track list per strip) to re-apply frozen levels, and read the master's
  two analysers for the correlation read-outs (silent: both stay '–'/'' ); now at rest it only keeps its slow
  (every 8th pass) master read-outs and fader colours, which are change-only;
- mxsMaster wrote the same text and classes every 8th pass (playing too); now only when the shown text changes;
- w9PanTick (pans' stereo field) skipped every settled pan but still listed every strip: at rest it returns;
- inmVis re-measured strip positions every ~60 frames only for inmMixer, which PM 3a already rests: at rest it returns.
Everything wakes with PM 3a (play, input, hit, resize, rebuild, a sound probe). UI.pm3a===false switches it off too."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag, mark=None):
    global s
    if (mark or new) in s: print(tag, 'already applied'); return
    assert s.count(old) == 1, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')

# 1. counters for the test
rep("const PM3A={rest:0,q:0,qt:0,sig:'',mxv:null,k:0,skip:0,draws:0,probes:0,wakes:0,inm:0};",
    "const PM3A={rest:0,q:0,qt:0,sig:'',mxv:null,k:0,skip:0,draws:0,probes:0,wakes:0,inm:0,mxs:0,pan:0,vis:0};/* mxs, pan, vis: task PM 3b */",
    'PM3B counters')

# 2. mxsTick at rest: only the slow, change-only master read-outs
OLD = "view=UI.mxView||'wave',dyn=!!(FDS[o.fd-1]&&FDS[o.fd-1].dyn);\n  for(const cv of MXV){if(!cv.isConnected)continue;const id=cv.dataset.id,H0=MXH.get(id);if(!H0)continue;const pl=H0.l[H0.i],pr=H0.r[H0.i];if(o.pkr)H0.pkm"
NEW = "view=UI.mxView||'wave',dyn=!!(FDS[o.fd-1]&&FDS[o.fd-1].dyn);\n  if(PM3A.rest){PM3A.mxs++;if(slow){mxsMaster();fdCssUp()}return}/* task PM 3b: at rest levels, peaks and correlation are frozen */\n  for(const cv of MXV){if(!cv.isConnected)continue;const id=cv.dataset.id,H0=MXH.get(id);if(!H0)continue;const pl=H0.l[H0.i],pr=H0.r[H0.i];if(o.pkr)H0.pkm"
rep(OLD, NEW, 'PM3B mxsTick')

# 3. mxsMaster: write text and classes only when they change
OLD = "if(o.mTp){const el=me.querySelector('.mxtp'),v=LM.tpMax;el.querySelector('b').textContent=v>-89?(v>0?'+':'')+v.toFixed(1):'–';el.classList.toggle('ov',v>T[3]);el.classList.toggle('near',v<=T[3]&&v>T[3]-1)}\n  if(o.mTgt){const el=me.querySelector('.mxtg'),s=LM.S,on=s>-69,d=s-T[2];el.querySelector('small').textContent='Target '+T[2];el.querySelector('b').textContent=on?(d>=0?'+':'')+d.toFixed(1)+' LU':'–';el.classList.toggle('ok',on&&Math.abs(d)<=1);el.classList.toggle('hot',on&&d>1&&d<=3);el.classList.toggle('over',on&&d>3);const em=el.querySelector('em');em.style.display=on?'block':'none';if(on)em.style.left=(clamp((d+12)/18,0,1)*100).toFixed(1)+'%'}}"
NEW = "if(o.mTp){const el=me.querySelector('.mxtp'),v=LM.tpMax,t=v>-89?(v>0?'+':'')+v.toFixed(1):'–',k=t+'|'+T[3];if(el._pm3!==k){el._pm3=k;/* task PM 3b: only when the shown text changes */el.querySelector('b').textContent=t;el.classList.toggle('ov',v>T[3]);el.classList.toggle('near',v<=T[3]&&v>T[3]-1)}}\n  if(o.mTgt){const el=me.querySelector('.mxtg'),s=LM.S,on=s>-69,d=s-T[2],t=on?(d>=0?'+':'')+d.toFixed(1)+' LU':'–',k=t+'|'+T[2];if(el._pm3!==k){el._pm3=k;el.querySelector('small').textContent='Target '+T[2];el.querySelector('b').textContent=t;el.classList.toggle('ok',on&&Math.abs(d)<=1);el.classList.toggle('hot',on&&d>1&&d<=3);el.classList.toggle('over',on&&d>3);const em=el.querySelector('em');em.style.display=on?'block':'none';if(on)em.style.left=(clamp((d+12)/18,0,1)*100).toFixed(1)+'%'}}}"
rep(OLD, NEW, 'PM3B mxsMaster')

# 4. w9PanTick at rest
OLD = "function w9PanTick(w){if(UI.w9pf===false||!mxsO().pan)return;"
NEW = "function w9PanTick(w){if(UI.w9pf===false||!mxsO().pan)return;if(PM3A.rest){PM3A.pan++;return}/* task PM 3b: at rest every pan has faded */"
rep(OLD, NEW, 'PM3B w9PanTick')

# 5. inmVis at rest (its only reader, inmMixer, rests; on the wake frame inmMixer gets null = every strip, once)
OLD = "kept by a scroll listener: no layout read on most frames */const w=document.getElementById('mixWin');if(!w||w.hidden||!MXV||FRN%2)return null;"
NEW = "kept by a scroll listener: no layout read on most frames */const w=document.getElementById('mixWin');if(!w||w.hidden||!MXV||FRN%2)return null;if(PM3A.rest){PM3A.vis++;return null}/* task PM 3b */"
rep(OLD, NEW, 'PM3B inmVis')

open(F, 'w', encoding='utf-8').write(s)
