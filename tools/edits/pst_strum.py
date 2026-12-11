#!/usr/bin/env python3
"""task PST (Ilja, 11 Dec): Strum on the arpeggiator page (Repeat): the 8th knob spreads a chord's notes in time, 0-100 ms per note.
It strums the arpeggiator's Chord style and the Scales chords on the pads (task PCH). Re-runnable on main's index.html:
python3 tools/edits/pst_strum.py index.html  (run after tools/edits/ppv_push_panel_v2.py)"""
import sys
p=sys.argv[1];s=open(p).read()
if 'strum:0/* task PST */' in s: print('already there');sys.exit()
def rep(a,b):
    global s
    assert s.count(a)==1,a[:80]; s=s.replace(a,b)
rep("const prpS=()=>{const d={style:'up',rate:4,oct:1,gate:60,swing:0,hold:false,vel:'hit'};","const prpS=()=>{const d={style:'up',rate:4,oct:1,gate:60,swing:0,hold:false,vel:'hit',strum:0/* task PST */};")
rep("p1Line(d,0,p1Cell8(['Style','Rate','Octaves','Gate','Swing','Hold','Velocity','']));","p1Line(d,0,p1Cell8(['Style','Rate','Octaves','Gate','Swing','Hold','Velocity','Strum']));")
rep("o.hold?'On':'Off',prpVelN(o)[1],''].map(x=>p1Short(x,8))));","o.hold?'On':'Off',prpVelN(o)[1],(o.strum|0)?(o.strum|0)+' ms':'Off'].map(x=>p1Short(x,8))));")
rep("p1Bar(Math.max(0,vl)/(PRP.VEL.length-1)),'']));","p1Bar(Math.max(0,vl)/(PRP.VEL.length-1)),p1Bar((o.strum|0)/100)]));")
rep("else if(i===6)lst('vel',PRP.VEL)}","else if(i===6)lst('vel',PRP.VEL);else if(i===7)prpSet('strum',clamp(Math.round((+o.strum||0)+dl),0,100))/* task PST */}")
rep("""  for(const p of ns){const src=H.find(h=>((p-h.p)%12+12)%12===0)||H[0],ts=src.ts.filter(t=>S.tracks.includes(t));if(!ts.length)continue;
    const key='prp:'+(++PRP.ser),hs=ts.map(t=>({t,h:voiceOn(t,clamp(p,0,127),v)}));LIVE.set(key,{p,v,hs,b:pb});PRP.out.set(key,now+ms)}""",
"""  /* task PST: Strum spreads the Chord style's notes, lowest first, o.strum ms apart (one-shot timeouts, nothing runs between steps) */
  const sm=o.style==='chord'?clamp(+o.strum||0,0,100):0;
  ns.forEach((p,i)=>{const go=()=>{if(i&&!(PRP.on&&PRP.held.size))return;const src=H.find(h=>((p-h.p)%12+12)%12===0)||H[0],ts=src.ts.filter(t=>S.tracks.includes(t));if(!ts.length)return;
    const key='prp:'+(++PRP.ser),hs=ts.map(t=>({t,h:voiceOn(t,clamp(p,0,127),v)}));LIVE.set(key,{p,v,hs,b:pb});PRP.out.set(key,performance.now()+ms)};if(i&&sm)setTimeout(go,i*sm);else go()});""")
open(p,'w').write(s);print('ok')
