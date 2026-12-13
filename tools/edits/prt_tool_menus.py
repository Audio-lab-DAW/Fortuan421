#!/usr/bin/env python3
# task PRT (Ilja, 13 Dec 2026 07:13): the piano roll's Slice tool cuts exactly in the middle of where the drawn line crosses each
# note (diagonal lines too), tiny notes can be cut, hit-testing is generous, the line is thinner and shows where each cut will land.
# Every tool on the piano roll's top bar gets its own right-click menu (Slice: Precise / Cut to grid + grid values, and options for
# Draw, Paint, Erase, Mute, Select, Hand, Zoom, Listen). Settings live in UI.prtm. Menu code is separate from the button drawing:
# it listens on document for right-clicks on '#prTools [data-tool]', so a redesigned bar keeps working as long as data-tool stays.
# Re-runnable on a fresh index.html.
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','index.html');s=open(p,encoding='utf-8').read()
def rep(a,b,n=1):
    global s
    assert s.count(a)==n,('anchor',a[:100],s.count(a))
    s=s.replace(a,b)
if 'task PRT' in s:
    print('already applied');raise SystemExit

# 1) slice: new cut finder (prtCuts) behind the old name
i=s.index("function sliceNotes(c,x0,y0,x1,y1,snapOn){");j=s.index("  c.notes=out;return cut}\n",i)+len("  c.notes=out;return cut}\n")
s=s[:i]+"""function sliceNotes(c,x0,y0,x1,y1,noFlip){/* task PRT: cut where prtCuts says (middle of each crossing; Alt flips Precise / grid) */
  const L=prtCuts(c,x0,y0,x1,y1,!noFlip);if(!L.length)return 0;const so=prtO('slice').sel,M=new Map(L.map(q=>[q.n,q.b])),out=[];
  if(so)c.notes.forEach(q=>q.sel=false);
  for(const n of c.notes){const b=M.get(n);if(b==null){out.push(n);continue}const A={...n,l:b-n.s},B={...n,s:b,l:n.s+n.l-b};if(so==='r'){A.sel=false;B.sel=true}else if(so==='b'){A.sel=B.sel=true}out.push(A,B)}
  c.notes=out;return L.length}
"""+s[j:]

# 2) pointer handlers
rep("if(e.button===2||PR.tool==='delete'){pushUndo();if(n)c.notes=c.notes.filter(q=>q!==n);pd={k:'erase'};dirty=true;return}",
    "if(e.button===2||PR.tool==='delete'){pushUndo();pd={k:'erase',p0:p};if(n&&prtEraseOk(n,pd))c.notes=c.notes.filter(q=>q!==n);dirty=true;return}/* task PRT: Erase options */")
rep("if(PR.tool==='scrub'){pd={k:'scrub'};const hit=c.notes.filter(n=>!n.m&&b>=n.s&&b<n.s+n.l).map(n=>n.p);prevSet(t,hit);PR.scrub=b;dirty=true;return}",
    "if(PR.tool==='scrub'){pd={k:'scrub'};prtScrub(t,c,b,p);PR.scrub=b;dirty=true;return}/* task PRT: Listen options */")
rep("if(PR.tool==='mute'){pushUndo();pd={k:'mute',done:new Set()};if(n){n.m=!n.m;pd.done.add(n)}dirty=true;return}",
    "if(PR.tool==='mute'){pushUndo();pd={k:'mute',done:new Set()};if(n)prtMute(c,n,pd);dirty=true;return}/* task PRT: Mute options */")
rep("pd={k:'rect',x0:x,y0:y,x1:x,y1:y,keep:new Set(c.notes.filter(q=>q.sel))};dirty=true;return}",
    "pd={k:'rect',x0:x,y0:y,x1:x,y1:y,keep:new Set(c.notes.filter(q=>q.sel)),st:PR.tool==='select'};dirty=true;return}")
rep("  const s=Math.max(0,sn?Math.floor(b/sn)*sn:b),made=stamp(c,p,s);prevSet(t,made.map(m=>m.p),made[0].v,true);\n  pd=PR.tool==='paint'?",
    "  const pai=PR.tool==='paint',pst=pai?prtStep(sn):sn,s=Math.max(0,pst?Math.floor(b/pst)*pst:b),made=prtStamp(c,p,s,pai);if(prtO('draw').hear)prevSet(t,made.map(m=>m.p),made[0].v,true);/* task PRT: Draw / Paint options */\n  pd=PR.tool==='paint'?")
rep("if(pd.k==='pan'){PR.x=pd.px-(x-pd.x0)/PR.ppb;PR.y=pd.py-(y-pd.y0);clampPR();dirty=true;return}",
    "if(pd.k==='pan'){const ax=prtO('move').ax;if(ax!=='y')PR.x=pd.px-(x-pd.x0)/PR.ppb;if(ax!=='x')PR.y=pd.py-(y-pd.y0);clampPR();dirty=true;return}/* task PRT: Hand direction lock */")
rep("if(pd.k==='scrub'){PR.scrub=b;prevSet(t,c.notes.filter(n=>!n.m&&b>=n.s&&b<n.s+n.l).map(n=>n.p));dirty=true;return}",
    "if(pd.k==='scrub'){PR.scrub=b;prtScrub(t,c,b,p);dirty=true;return}")
rep("if(pd.k==='erase'){const n=hitN(c,b,p);if(n){c.notes=c.notes.filter(q=>q!==n);dirty=true}return}",
    "if(pd.k==='erase'){const n=hitN(c,b,p);if(n&&prtEraseOk(n,pd)){c.notes=c.notes.filter(q=>q!==n);dirty=true}return}")
rep("if(pd.k==='mute'){const n=hitN(c,b,p);if(n&&!pd.done.has(n)){n.m=!n.m;pd.done.add(n);dirty=true}return}",
    "if(pd.k==='mute'){const n=hitN(c,b,p);if(n&&!pd.done.has(n)){prtMute(c,n,pd);dirty=true}return}")
rep("if(pd.k==='slice'){pd.x1=x;pd.y1=y;dirty=true;return}",
    "if(pd.k==='slice'){pd.x1=prtO('slice').v?pd.x0:x;pd.y1=y;pd.alt=e.altKey;dirty=true;return}/* task PRT: straight-down lock, Alt flips the mode live */")
rep("    for(const n of c.notes)n.sel=pd.keep.has(n)||(n.p>=p1&&n.p<=p2&&n.s<a2&&n.s+n.l>a1);dirty=true;return}",
    "    const so=pd.st?prtO('select'):null,all=so&&so.all,ins=so&&so.m==='in';/* task PRT: Select options */\n    for(const n of c.notes)n.sel=pd.keep.has(n)||((all||(n.p>=p1&&n.p<=p2))&&(ins?n.s>=a1&&n.s+n.l<=a2:n.s<a2&&n.s+n.l>a1));dirty=true;return}")
i=s.index("  if(pd.k==='paint'){const s=sn?Math.floor(b/sn)*sn:b;");j=s.index("dirty=true;return}\n",i)+len("dirty=true;return}\n")
s=s[:i]+"  if(pd.k==='paint'){prtPaintMove(t,c,b,p,sn);dirty=true;return}/* task PRT: Paint step, follow up/down, replace */\n"+s[j:]
rep("zoomPR(pd.out||e.button===2?1/1.6:1.6,pd.x0,pd.y0)","{const F=prtO('zoom').f||1.6;zoomPR(pd.out||e.button===2?1/F:F,pd.x0,pd.y0)}/* task PRT: zoom step */")
rep("PR.x=a;PR.rh=clamp(gh/Math.max(3,hi-lo+1),5,40);PR.y=(127-hi)*PR.rh}","PR.x=a;if(prtO('zoom').box!=='time'){PR.rh=clamp(gh/Math.max(3,hi-lo+1),5,40);PR.y=(127-hi)*PR.rh}}")

# 3) the slice line: 1 px, with the cut marks where each note will be cut
rep("if(pd&&pd.k==='slice'){g.strokeStyle='#ff6b6b';g.lineWidth=2;g.setLineDash([5,3]);g.beginPath();g.moveTo(pd.x0,pd.y0);g.lineTo(pd.x1,pd.y1);g.stroke();g.setLineDash([])}",
    "if(pd&&pd.k==='slice')prtSliceDraw(g,c);/* task PRT: thin line + cut marks */")

# 4) help text
rep("'Slice (C)|Drag a line across notes to cut them where the line crosses. Hold Alt for a cut off the grid.|prslice'",
    "'Slice (C)|Drag a line across notes: each note is cut in the middle of where the line crosses it. Click a note to cut it right there. Alt switches Precise / grid for one cut. Right-click for options.|prslice'")

import re
for tl in ['draw','paint','delete','mute','select','move','zoom','scrub']:
    m=re.search(r"'#prTools \[data-tool="+tl+r"\]':'([^|]*)\|((?:[^'\\]|\\.)*?)(\|[a-z]+)?'",s);assert m,tl
    s=s[:m.start(2)]+m.group(2).rstrip()+' Right-click for options.'+s[m.end(2):]
rep("to erase them. Right-click does the same with any tool. Right-click for options.","to erase them. Right-click for options.")
# 5) the block
BLOCK=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'prt_block.js'),encoding='utf-8').read()
rep("/* ===== end task SF2 ===== */\n","/* ===== end task SF2 ===== */\n"+BLOCK)
open(p,'w',encoding='utf-8').write(s);print('ok')
