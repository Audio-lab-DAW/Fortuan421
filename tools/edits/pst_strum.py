#!/usr/bin/env python3
"""task PST (Ilja, 11 Dec): Strum on the arpeggiator page (Repeat): the 8th knob spreads a chord's notes in time, 0-100 ms per note.
It strums the arpeggiator's Chord style and the Scales chords on the pads (task PCH). Re-runnable on main's index.html:
python3 tools/edits/pst_strum.py index.html  (run after tools/edits/ppv_push_panel_v2.py)"""
import sys
p=sys.argv[1];s=open(p).read()
V1='strum:0/* task PST */' in s
if V1 and 'function pstOrder' in s and '/* PPV 14 */' in s and 'slast:' in s and '/* PST 5 */' in s and '/* PST 7 */' in s: print('already there');sys.exit()
def rep(a,b):
    global s
    assert s.count(a)==1,a[:80]; s=s.replace(a,b)
if not V1:
    rep("const prpS=()=>{const d={style:'up',rate:4,oct:1,gate:60,swing:0,hold:false,vel:'hit'};","const prpS=()=>{const d={style:'up',rate:4,oct:1,gate:60,swing:0,hold:false,vel:'hit',strum:0/* task PST */};")
    rep("p1Line(d,0,p1Cell8(['Style','Rate','Octaves','Gate','Swing','Hold','Velocity','']));","p1Line(d,0,p1Cell8(['Style','Rate','Octaves','Gate','Swing','Hold','Velocity','Strum']));")
    rep("o.hold?'On':'Off',prpVelN(o)[1],''].map(x=>p1Short(x,8))));","o.hold?'On':'Off',prpVelN(o)[1],(o.strum|0)?(o.strum|0)+' ms':'Off'].map(x=>p1Short(x,8))));")
    rep("p1Bar(Math.max(0,vl)/(PRP.VEL.length-1)),'']));","p1Bar(Math.max(0,vl)/(PRP.VEL.length-1)),p1Bar((o.strum|0)/100)]));")
    rep("else if(i===6)lst('vel',PRP.VEL)}","else if(i===6)lst('vel',PRP.VEL);else if(i===7)prpSet('strum',clamp(Math.round((+o.strum||0)+dl),0,100))/* task PST */}")
    rep("""  for(const p of ns){const src=H.find(h=>((p-h.p)%12+12)%12===0)||H[0],ts=src.ts.filter(t=>S.tracks.includes(t));if(!ts.length)continue;
        const key='prp:'+(++PRP.ser),hs=ts.map(t=>({t,h:voiceOn(t,clamp(p,0,127),v)}));LIVE.set(key,{p,v,hs,b:pb});PRP.out.set(key,now+ms)}""",
    """  /* task PST: Strum spreads the Chord style's notes, lowest first, o.strum ms apart (one-shot timeouts, nothing runs between steps) */
      /* PST 2 (Ilja, 18:19): with Strum on, every style strums: each step plays all the held notes (with their octaves) spread strum ms apart,
         in the style's direction: Up low to high, Down high to low, Up-down / Down-up alternate per step, Random shuffled. Strum off = arpeggio. */
      const sOn=+o.strum>0,SN=sOn&&o.style!=='chord'?pstOrder(seq,o.style):ns,sm=sOn?clamp(+o.strum||0,0,100):0;
      SN.forEach((p,i)=>{const go=()=>{if(i&&!(PRP.on&&PRP.held.size))return;const src=H.find(h=>((p-h.p)%12+12)%12===0)||H[0],ts=src.ts.filter(t=>S.tracks.includes(t));if(!ts.length)return;
        const key='prp:'+(++PRP.ser),hs=ts.map(t=>({t,h:voiceOn(t,clamp(p,0,127),v)}));LIVE.set(key,{p,v,hs,b:pb});PRP.out.set(key,performance.now()+ms)};if(i&&sm)setTimeout(go,i*sm);else go()});""")
elif 'function pstOrder' not in s:
    rep('''  const sm=o.style==='chord'?clamp(+o.strum||0,0,100):0;
  ns.forEach((p,i)=>{''','''  /* PST 2 (Ilja, 18:19): with Strum on, every style strums: each step plays all the held notes (with their octaves) spread strum ms apart,
     in the style's direction: Up low to high, Down high to low, Up-down / Down-up alternate per step, Random shuffled. Strum off = arpeggio. */
  const sOn=+o.strum>0,SN=sOn&&o.style!=='chord'?pstOrder(seq,o.style):ns,sm=sOn?clamp(+o.strum||0,0,100):0;
  SN.forEach((p,i)=>{''')
if '/* PPV 14 */' not in s:
    a3="LIVE.set(key,{p,v,hs,b:pb});PRP.out.set(key,performance.now()+ms)};"
    assert s.count(a3)==1
    s=s.replace(a3,"LIVE.set(key,{p,v,hs,b:pb});PRP.out.set(key,performance.now()+ms);if(i)try{p1pFlashNote(p)}catch(e){}/* PPV 14 */};")
if 'slast:' not in s:
    # PST 4 (Ilja, 11 Dec 18:40): Mode = Arp / Arp + Strum / Strum (9th knob on the Repeat page), Strum up to 1000 ms, "Off 100" when off
    rep("strum:0/* task PST */","strum:0/* task PST */,smode:'',slast:'both'")
    rep("const sOn=+o.strum>0,","const sOn=pstMode(o)==='both'&&+o.strum>0,")
    rep("sm=sOn?clamp(+o.strum||0,0,100):0;","sm=sOn?clamp(+o.strum||0,0,1000):0;/* PST 4 */")
    rep("(o.strum|0)?(o.strum|0)+' ms':'Off'].map(x=>p1Short(x,8))));","pstLbl(o)].map(x=>p1Short(x,8))));")
    rep("p1Bar((o.strum|0)/100)]));","p1Bar(pstMode(o)==='arp'?0:(+o.strum||0)/1000)]));")
    rep("prpSet('strum',clamp(Math.round((+o.strum||0)+dl),0,100))/* task PST */","pstKnob(dl)/* task PST */")
if '/* PST 5 */' not in s:
    # PST 5 (Ilja, 11 Dec 18:49): Strum max 250 ms; in Arp + Strum a held chord strums through all its notes before the next step starts
    a=("clamp(+o.strum||0,0,1000):0;/* PST 4 */" if "clamp(+o.strum||0,0,1000):0;/* PST 4 */" in s else "clamp(+o.strum||0,0,1000):0;")
    rep(a,"clamp(+o.strum||0,0,250):0;/* PST 4 */{const t0=performance.now();if(sm&&SN.length>1){if(PST.bz>t0&&PRP.cnt)return;PST.bz=t0+SN.length*sm-5}}/* PST 5 */")
    rep("(+o.strum||0)/1000)]));","(+o.strum||0)/250)]));")
if '/* PST 7 */' not in s:
    # PST 7 (11 Dec): a strum's later notes belong to the hold that started them: let go (all pads) and press again, and they never sound
    rep("SN.forEach((p,i)=>{const go=()=>{if(i&&!(PRP.on&&PRP.held.size))return;","const g0=PST.gen|0;/* PST 7 */SN.forEach((p,i)=>{const go=()=>{if(i&&(!(PRP.on&&PRP.held.size)||(PST.gen|0)!==g0))return;")
A2='function prpStep(o,r){'
assert s.count(A2)==1
if 'function pstOrder' not in s: s=s.replace(A2,"function pstOrder(seq,sty){const u=[...new Set(seq)].sort((a,b)=>a-b),up=PRP.cnt%2===0;if(sty==='down'||(sty==='updown'&&!up)||(sty==='downup'&&up))u.reverse();else if(sty==='rand')for(let i=u.length-1;i>0;i--){const j=Math.floor(Math.random()*(i+1));[u[i],u[j]]=[u[j],u[i]]}return u}\n"+A2)
if "PRP.now=(typeof SN" not in s: s=s.replace("PRP.cnt++;PRP.now=ns.slice();","PRP.cnt++;PRP.now=(typeof SN!=='undefined'?SN:ns).slice();",1)
open(p,'w').write(s);print('ok')
