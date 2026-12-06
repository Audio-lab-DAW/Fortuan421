#!/usr/bin/env python3
"""Task PM 5a: the harmonic ruler's piano strip (NI_hrDraw) keeps its drawing list.
Re-runnable edit of index.html with asserted anchors.  python3 tools/perf/pm/pm5a.py [index.html]
The ruler is drawn under every live spectrum view each time the view draws (the Map strip's spectrum: every other frame,
120 a second at 240 Hz). Its piano part (background, ~130 keys, the song key's marks, octave lines and C labels) only depends on
the box, the axis, the song key and the look, yet each draw recomputed two logarithms per key and set fillStyle for every rect.
Now the list of rects and labels (the same doubles, the same order) is kept per box/axis/key/look (pm5aKb, at most 8 lists)
and replayed; fillStyle is set only when it changes and the label font, baseline and alignment once (setting the same
value again draws nothing different). The pixels are the same (pm5a_bench.py compares them); the peaks part only keeps its
labels' widths (measureText per font and text, cleared when a font finishes loading)."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag, n=1):
    global s
    if new in s and old not in s: print(tag, 'already applied'); return
    assert s.count(old) == n, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')

OLD = ("  g.fillStyle='rgba(5,7,12,.82)';g.fillRect(b.x,b.y,b.w,b.h);\n"
"  const m0=Math.floor(NI_midi(b.lo)),m1=Math.ceil(NI_midi(b.hi));\n"
"  for(let m=m0;m<=m1;m++){const pc=((m%12)+12)%12,xa=X(NI_hz(m-.5)),xb=X(NI_hz(m+.5));\n"
"    if(sw>=1.6){const blk=[1,3,6,8,10].includes(pc);if(blk){g.fillStyle='rgba(0,0,0,.75)';g.fillRect(xa,b.y,xb-xa,b.h*.58)}else{g.fillStyle='rgba(255,255,255,.07)';g.fillRect(xa,b.y,xb-xa,b.h)}}\n"
"    if(key&&key.pcs&&key.pcs.includes(pc)&&sw>=1.6){g.fillStyle='rgba(245,200,76,.28)';g.fillRect(xa,b.y+b.h-2,Math.max(1,xb-xa-.5),2)}\n"
"    if(pc===0){const x=X(NI_hz(m-.5));g.fillStyle=L.tick;g.fillRect(Math.round(x),b.y,1,b.h);const oc=Math.floor(m/12)-1,ow=sw*12;\n"
"      if(ow>=18&&oc>=0){g.font='7px '+L.mono;g.textBaseline='middle';g.textAlign='left';g.fillStyle=L.mut;g.fillText('C'+oc,x+2,b.y+b.h/2+.5)}}}\n")
NEW = ("  pm5aKbDraw(g,pm5aKb(b,X,sw,key,L),L);/* task PM 5a: the piano part from a kept list (pm5aKb) */\n")
rep(OLD, NEW, 'PM5A NI_hrDraw')
rep("const t=it.q.note.txt+(it.q.ring?' rings':''),tw=g.measureText(t).width+6;",
    "const t=it.q.note.txt+(it.q.ring?' rings':''),tw=pm5aTw(g,t)+6;/* task PM 5a: kept widths */",
    'PM5A label widths')

HELP = ("/* ===== task PM 5a (lane PM): the harmonic ruler's piano part as a kept list (tools/perf/pm/pm5a.py). pm5aKb builds, for a box, axis,\n"
"   song key and look, exactly the rects and labels NI_hrDraw drew (same expressions, same order); pm5aKbDraw replays them, setting\n"
"   fillStyle only when it changes and the label font once. At most 8 lists are kept. ===== */\n"
"const PM5A={kb:new Map(),builds:0,draws:0};\n"
"function pm5aKb(b,X,sw,key,L){const pcs=key&&key.pcs,k=b.x+','+b.y+','+b.w+','+b.h+','+b.lo+','+b.hi+','+(pcs?pcs.join('.'):'-')+','+L.tick+','+L.mut+','+L.mono;\n"
"  let E=PM5A.kb.get(k);if(E)return E;PM5A.builds++;const R=[['rgba(5,7,12,.82)',b.x,b.y,b.w,b.h]];const m0=Math.floor(NI_midi(b.lo)),m1=Math.ceil(NI_midi(b.hi));\n"
"  for(let m=m0;m<=m1;m++){const pc=((m%12)+12)%12,xa=X(NI_hz(m-.5)),xb=X(NI_hz(m+.5));\n"
"    if(sw>=1.6){const blk=[1,3,6,8,10].includes(pc);if(blk)R.push(['rgba(0,0,0,.75)',xa,b.y,xb-xa,b.h*.58]);else R.push(['rgba(255,255,255,.07)',xa,b.y,xb-xa,b.h])}\n"
"    if(key&&key.pcs&&key.pcs.includes(pc)&&sw>=1.6)R.push(['rgba(245,200,76,.28)',xa,b.y+b.h-2,Math.max(1,xb-xa-.5),2]);\n"
"    if(pc===0){const x=X(NI_hz(m-.5));R.push([L.tick,Math.round(x),b.y,1,b.h]);const oc=Math.floor(m/12)-1,ow=sw*12;\n"
"      if(ow>=18&&oc>=0)R.push([null,'C'+oc,x+2,b.y+b.h/2+.5])}}\n"
"  E={R,font:'7px '+L.mono};if(PM5A.kb.size>=8)PM5A.kb.clear();PM5A.kb.set(k,E);return E}\n"
"function pm5aKbDraw(g,E,L){PM5A.draws++;let cur=null,tx=false;for(const r of E.R){if(r[0]===null){if(!tx){tx=true;g.font=E.font;g.textBaseline='middle';g.textAlign='left'}\n"
"    if(cur!==L.mut){cur=L.mut;g.fillStyle=cur}g.fillText(r[1],r[2],r[3])}else{if(r[0]!==cur){cur=r[0];g.fillStyle=cur}g.fillRect(r[1],r[2],r[3],r[4])}}}\n"
"/* the peak labels' widths: measureText per font, letter spacing and text, kept until a font finishes loading (at most 400) */\n"
"PM5A.tw=new Map();try{document.fonts.addEventListener('loadingdone',()=>PM5A.tw.clear())}catch(e){}\n"
"function pm5aTw(g,t){const k=g.font+'|'+(g.letterSpacing||'')+'|'+t;let w=PM5A.tw.get(k);if(w===undefined){w=g.measureText(t).width;if(PM5A.tw.size>=400)PM5A.tw.clear();PM5A.tw.set(k,w)}return w}\n"
"/* ===== end of task PM 5a ===== */\n")
ANCH = "function NI_hrDraw(g,b,pk,o){"
if 'function pm5aKb(' in s: print('PM5A helper already applied')
else:
    assert s.count(ANCH) == 1; i = s.rfind('\n/* the ruler: a piano strip', 0, s.index(ANCH)); assert i > 0
    s = s[:i+1] + HELP + s[i+1:]; print('PM5A helper applied')
open(F, 'w', encoding='utf-8').write(s)
