#!/usr/bin/env python3
"""task P1W5 (Ilja, 10 Dec 2026): more pad cues. Accent off: a band of rows sweeping from top to bottom. Repeat on/off: the same pair,
for the Repeat code to call (P1W.cue(d,'rep'|'repoff'), also window.p1Cue). Device and Browse buttons: a ripple of rings from the centre
of the grid. Same shades (centre line full colour, neighbours dimmer), ends with a full repaint.
Run: python3 tools/edits/p1w5_more_cues.py index.html"""
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
if 'task P1W5' in s:
    print('already applied'); sys.exit(0)
def rep(old, new):
    global s
    assert s.count(old) == 1, (s.count(old), old[:70])
    s = s.replace(old, new)
rep("  if(fx.k==='acc')return tri(ms/fx.ms);",
    "  if(fx.k==='acc'||fx.k==='rep')return tri(ms/fx.ms);\n"
    "  if(fx.k==='accoff'||fx.k==='repoff'){const f=8.5-10*ms/fx.ms,dd=Math.abs(y-f);return dd<.5?1:dd<1.5?.4:0}/* task P1W5: rows from top to bottom */\n"
    "  if(fx.k==='rip'){const r=Math.hypot(x-3.5,y-3.5),f=-.5+6*ms/fx.ms,dd=Math.abs(r-f);return dd<.45?1:dd<1.1?.4:0}/* task P1W5: rings from the centre */")
rep("ms:k==='acc'?200:k==='sc'?260:250}", "ms:k==='acc'||k==='rep'?200:k==='sc'?260:k==='rip'?260:k==='accoff'||k==='repoff'?220:250}")
rep("else if(!!st.accent&&!a0)p1wStart(d,'acc');", "else if(!!st.accent&&!a0)p1wStart(d,'acc');else if(!st.accent&&a0)p1wStart(d,'accoff');")
anchor = "\n/* the Push 1 block on the page: the brightness sliders, grouped */"
assert s.count(anchor) == 1
block = r"""
/* task P1W5: outside every other Push wrapper (the browser takes Device and Browse presses): a ripple from the centre of the pads.
   Repeat (being built) calls P1W.cue(d,'rep') when turned on and P1W.cue(d,'repoff') when turned off. */
P1W.cue=(d,k)=>{try{p1wStart(d,k)}catch(e){console.error('Fortuan 4:2:1 Push 1 waves',e)}};window.p1Cue=P1W.cue;
{const pf=CTL.profs.find(p=>p.id==='push1'),_m=pf.msg;
  pf.msg=function(d,a){const r=_m.apply(this,arguments);try{if(d&&d.p1&&!ML.on&&(a[0]&0xF0)===0xB0&&(a[1]===110||a[1]===111)&&a[2]>0&&!(PBR.fl&&PBR.fl.has(d)))p1wStart(d,'rip')}catch(e){console.error('Fortuan 4:2:1 Push 1 waves',e)}return r}}
"""
s = s.replace(anchor, block + anchor)
open(p, 'w', encoding='utf-8').write(s)
print('ok')
