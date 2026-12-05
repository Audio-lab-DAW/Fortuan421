#!/usr/bin/env python3
"""Task PM 3a: the mixer at rest. Re-runnable edit of index.html with asserted anchors. python3 tools/perf/pm/pm3a.py [index.html]
While nothing plays, the mixer still drew every strip's picture every second frame (and read every strip's analysers, and
restyled the fader meters' veils), for pictures that no longer change. Now, once every strip has been silent for 220
pictures (the waveform and spectrogram histories have scrolled empty, the stereo trails have faded) and for the peak hold
time (at most 10 s) + 0.5 s, and no strip shows a fun view (those animate by time), the strips' pictures and the fader
veils stop. They wake at once on: playing, held notes, a hit (LHIT), any input (LINT: pointer, key, wheel), a resize or
zoom (FITV, ZOOM), a rebuilt mixer (MXV), a class change of the mixer, body or html, a mixer view setting; and a sound
probe every 4th rest pass (every 8th frame) reads the strips' analysers: any level wakes them (input monitoring).
Number read-outs and knob pictures (slow, change-only), the cables, the pans and the sidechain window run as before.
UI.pm3a===false switches it off."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag, mark=None):
    global s
    if (mark or new) in s: print(tag, 'already applied'); return
    assert s.count(old) == 1, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')

BLOCK = r"""/* ===== task PM 3a (lane PM): the mixer at rest. tools/perf/pm/pm3a.py, docs/backlog-log.md 'task PM 3a' =====
   pm3Rest(w) is asked by drawMixer before the strips' pictures: true = everything they show is settled and silent, skip them
   (and inmMixer's veils). PM3A counts what happened (rest passes, draws, probes, wakes) for the test. */
const PM3A={rest:0,q:0,qt:0,sig:'',mxv:null,k:0,skip:0,draws:0,probes:0,wakes:0,inm:0};
function pm3Ans(cv){const id=cv.dataset.id;if(id==='master')return typeof anL!=='undefined'?[anL,anR]:[];const N=NODES.get(id);return N?[N.aL,N.aR]:[]}
function pm3Cvs(){return W9.pv?MXV.concat(W9.pv):MXV}
function pm3Busy(now){return play.on||(typeof LIVE==='object'&&LIVE&&LIVE.size>0)||now-LINT<2500||!!(ctx&&ctx.currentTime-LHIT<3)}
function pm3Sig(w){return[FITV,ZOOM,MXV.length,W9.pv?W9.pv.length:0,w.className,document.body.className,document.documentElement.className,UI.mxView,S.mxvM,UI.lite?1:0].join('|')}
function pm3Rest(w){const P=PM3A,now=performance.now();
  if(UI.pm3a===false||!ctx){P.rest=0;P.q=0;return false}
  if(P.rest){/* resting: wake on anything that can change the pictures */let wake=pm3Busy(now)||P.mxv!==MXV||pm3Sig(w)!==P.sig;
    if(!wake&&++P.k%4===0){P.probes++;for(const cv of pm3Cvs()){for(const an of pm3Ans(cv))if(an&&peakOf(an)>0){wake=true;break}if(wake)break}}
    if(!wake){P.skip++;return true}P.rest=0;P.q=0;P.wakes++;P.draws++;return false}
  /* drawing: was the last pass silent everywhere? (the peaks it read are kept on each analyser; no new read here) */
  let quiet=!pm3Busy(now)&&P.mxv===MXV;if(quiet)for(const cv of pm3Cvs()){for(const an of pm3Ans(cv)){const m=an&&an._ms;if(m&&m.lin>0){quiet=false;break}}if(!quiet)break}
  if(!quiet){P.q=0;P.mxv=MXV;P.draws++;return false}
  if(!P.q)P.qt=now;P.q++;
  if(P.q>=220&&now-P.qt>=Math.min(mtrHold(),10000)+500){let fun=false;for(const cv of pm3Cvs())if((cv.dataset.v||w9VOf(cv.dataset.id))==='fun'){fun=true;break}
    if(!fun){P.rest=1;P.k=0;P.sig=pm3Sig(w);P.skip++;return true}}
  P.draws++;return false}
/* ===== end of task PM 3a ===== */
"""
rep("function drawMixer(){const w=$('#mixWin');", BLOCK + "function drawMixer(){const w=$('#mixWin');", 'block', 'const PM3A=')
rep("if(slow)ltMxCtl(w);/* task LT H15 A: knob pictures only when the value changed */",
    "if(slow)ltMxCtl(w);/* task LT H15 A: knob pictures only when the value changed */if(pm3Rest(w))return;/* task PM 3a: settled and silent: no pictures */",
    'gate')
rep("function inmMixer(off){const w=document.getElementById('mixWin');if(!w||w.hidden||!MXV||FRN%2)return;",
    "function inmMixer(off){const w=document.getElementById('mixWin');if(!w||w.hidden||!MXV||FRN%2)return;if(PM3A.rest){PM3A.inm++;return}/* task PM 3a */",
    'inm')
open(F, 'w', encoding='utf-8').write(s)
