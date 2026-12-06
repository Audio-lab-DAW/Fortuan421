#!/usr/bin/env python3
"""Task PM 5b: the Map strip's spectrum skips a draw when 421Thalamus sent no new samples since the last one.
Re-runnable edit of index.html with asserted anchors.  python3 tools/perf/pm/pm5b.py [index.html]
At 240 Hz the strip draws 120 times a second while 421Thalamus sends ~60 meter lines a second: every other spectrum draw
read the same samples (nbMSpec is kept per NBM.tick) and drew the same curve. Now, while the engine feeds (nbMLive), the
spectrum box keeps its picture when the engine tick, its size, sources, colour mode, hold, range and activity are unchanged;
the next draw takes the skipped time with it (st.dt summed for the slow automatic top; the trace's own clock already measures
real time, and its read-interval estimate t.dt is advanced as for the skipped draws, pm5bN), so smoothing, hold fall and the
top move at the same speed. The web engine path (no feed) and screens at 60 Hz (draws below the engine's rate) are unchanged."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag, n=1):
    global s
    if new in s and old not in s: print(tag, 'already applied'); return
    assert s.count(old) == n, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')

rep("    if(k==='spec'){if(!lfTk('spec','grid'))st.micro=true;ov.hold=lfTk('spec','hold')}\n",
    "    if(k==='spec'){if(!lfTk('spec','grid'))st.micro=true;ov.hold=lfTk('spec','hold');if(pm5bSkip(ov,M,w,h,st))continue}/* task PM 5b */\n",
    'PM5B lfMvFrame')
rep("tr.push({an,col,col2:si?null:(typeof col==='string'?col:INS.SPC.c2),dash:true,hold:!!ov.hold,fall:21,anAvg:true,sil:-104,st:M.ss[k]||(M.ss[k]={})})});",
    "tr.push({an,col,col2:si?null:(typeof col==='string'?col:INS.SPC.c2),dash:true,hold:!!ov.hold,fall:21,anAvg:true,sil:-104,st:M.ss[k]||(M.ss[k]={}),pmN:st.pmN||1})});",
    'PM5B insSpoSpec')
rep("first||dt>1){t.sm=new Float32Array(gw).fill(-240);t.mh=new Float32Array(gw).fill(-240);dt=0}dt=Math.min(.25,dt);t.dt=t.dt?t.dt*.9+dt*.1:dt;",
    "first||dt>1){t.sm=new Float32Array(gw).fill(-240);t.mh=new Float32Array(gw).fill(-240);dt=0}dt=Math.min(.25,dt);t.dt=pm5bN(t.dt,dt,o.pmN);",
    'PM5B _spTr')
HELP = ("/* ===== task PM 5b (lane PM): the Map strip's spectrum skips a draw without new 421Thalamus samples (tools/perf/pm/pm5b.py) ===== */\n"
"const PM5B={skip:0,draws:0};\n"
"function pm5bSkip(ov,M,w,h,st){st.pmN=1;let live=false;try{live=typeof nbMLive==='function'&&nbMLive()}catch(e){}\n"
"  const sg=live&&!LFMV.force?[NBM.tick,w,h,ov.src.join(','),st.cm,st.col,st.micro,!!ov.hold,ov.rng,st.active].join('|'):'';\n"
"  if(sg&&sg===M.pm5bS){M.pm5bDt=(M.pm5bDt||0)+st.dt;M.pm5bN=(M.pm5bN||0)+1;PM5B.skip++;return true}\n"
"  M.pm5bS=sg;if(M.pm5bN){st.dt+=M.pm5bDt;st.pmN=M.pm5bN+1}M.pm5bDt=0;M.pm5bN=0;PM5B.draws++;return false}\n"
"/* the read-interval estimate (t.dt*.9+dt*.1 per draw), advanced as if n draws of dt/n had happened */\n"
"function pm5bN(p,dt,n){if(!p)return dt;if(!(n>1))return p*.9+dt*.1;const q=Math.pow(.9,n);return p*q+dt/n*(1-q)}\n")
if 'const PM5B=' in s: print('PM5B helpers already applied')
else: rep("const PM1B={s:'',n:0,skip:0,draws:0};\n", HELP + "const PM1B={s:'',n:0,skip:0,draws:0};\n", 'PM5B helpers')
open(F, 'w', encoding='utf-8').write(s)
