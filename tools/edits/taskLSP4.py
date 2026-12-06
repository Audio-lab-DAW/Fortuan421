#!/usr/bin/env python3
"""Task LSP 4 (Ilja, 6 Dec 2026, 22:54): the paper grain follows the round corners of what it goes round (no dark boxes), the lamp's whole
group is left out of it as one body, the grain is finer and a fifth fainter, and level meters are sunk-in parts with no grain.
Patches this task's own LSP 3 engine block. Run from the repository root: python3 tools/edits/taskLSP4.py   (re-run on a fresh index.html after a rebase)"""
import io, sys
P = 'index.html'
s = io.open(P, encoding='utf-8').read()
if 'task LSP 4' in s: sys.exit('already applied')
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:70])
    s = s.replace(a, b, 1)
# the height map: level meters are sunk in (no grain on them)
rep("['label.tgl>i',-1.5],['.lcd',-1.5],", "['label.tgl>i',-1.5],['.lcd',-1.5],['.tdm',-1.5]/* task LSP 4: a level meter is a sunk-in light of its own */,")
# a finer, fainter grain
rep('baseFrequency="1.1 1.5" numOctaves="2" seed="11" stitchTiles="stitch" result="n"/><feDiffuseLighting in="n" surfaceScale=".9"',
    'baseFrequency="2.1 2.7" numOctaves="2" seed="11" stitchTiles="stitch" result="n"/><feDiffuseLighting in="n" surfaceScale=".8"')
rep(".lspL>.lspG>b{position:absolute;inset:0;opacity:.42;", ".lspL>.lspG>b{position:absolute;inset:0;opacity:.33;")
# holes with the corners of the thing they go round (task LSP 4)
rep("""   hole=(g,b,a0,b0,a1,b1)=>{const x0=Math.max(a0,b.x-g.x-1),y0=Math.max(b0,b.y-g.y-1),x1=Math.min(a1,b.x+b.w-g.x+1),y1=Math.min(b1,b.y+b.h-g.y+1);
    return x1>x0&&y1>y0?'M'+x0.toFixed(1)+' '+y0.toFixed(1)+'H'+x1.toFixed(1)+'V'+y1.toFixed(1)+'H'+x0.toFixed(1)+'Z':''};""",
"""   rnum=b=>{if(b.rad==='50%'||(b.el&&b.el.tagName==='svg'))return Array(4).fill(Math.min(b.w,b.h)/2);if(!b.el)return[0,0,0,0];const c=getComputedStyle(b.el),m=Math.min(b.w,b.h)/2;
    return[c.borderTopLeftRadius,c.borderTopRightRadius,c.borderBottomRightRadius,c.borderBottomLeftRadius].map(v=>{const n=parseFloat(v)||0;return Math.min(m,/%/.test(v)?n/100*Math.min(b.w,b.h):n)})},
   /* task LSP 4: a hole has the round corners of what it goes round, and sits .4 px outside it */
   hole=(g,b,a0,b0,a1,b1)=>{const o=.4,X0=b.x-g.x-o,Y0=b.y-g.y-o,X1=b.x+b.w-g.x+o,Y1=b.y+b.h-g.y+o,x0=Math.max(a0,X0),y0=Math.max(b0,Y0),x1=Math.min(a1,X1),y1=Math.min(b1,Y1),f=v=>v.toFixed(1);
    if(!(x1>x0&&y1>y0))return'';if(x0!==X0||y0!==Y0||x1!==X1||y1!==Y1)return'M'+f(x0)+' '+f(y0)+'H'+f(x1)+'V'+f(y1)+'H'+f(x0)+'Z';
    const r=(b.rn||(b.rn=rnum(b))).map(v=>v?v+o:0),arc=(v,x,y)=>v?'A'+f(v)+' '+f(v)+' 0 0 1 '+f(x)+' '+f(y):'';
    return'M'+f(x0+r[0])+' '+f(y0)+'H'+f(x1-r[1])+arc(r[1],x1,y0+r[1])+'V'+f(y1-r[2])+arc(r[2],x1-r[2],y1)+'H'+f(x0+r[3])+arc(r[3],x0,y1-r[3])+'V'+f(y0+r[0])+arc(r[0],x0+r[0],y0)+'Z'};""")
# the lamp's group is one body: the grain leaves the whole group out
rep("""const cut=new Set();
    /* a control inside another""", """const cut=new Set(),gb=[];
    /* task LSP 4: the group a lamp sits in is one body with it, left out of the grain whole */
    for(const l of Ls)if(l.grp&&!cut.has(l.grp)){cut.add(l.grp);const b=Object.assign(loc(l.grp.getBoundingClientRect()),{el:l.grp});gb.push(b);cp+=hole(g,b,a0,b0,a1,b1)}
    /* a control inside another""")
rep("for(const b of C.concat(Ls)){if(cut.has(b.el))continue;let inner=false;for(const o of C)if(o!==b&&o.el!==b.el&&o.el.contains(b.el)){inner=true;break}if(inner)continue;cut.add(b.el);cp+=hole(g,b,a0,b0,a1,b1)}",
    "/* largest first; a box that lies within one already cut is left alone (two holes over each other would fill again) */\n    for(const b of C.concat(Ls).sort((p,q)=>q.w*q.h-p.w*p.h)){if(cut.has(b.el))continue;let inner=false;for(const o of gb)if(b.x<o.x+o.w&&o.x<b.x+b.w&&b.y<o.y+o.h&&o.y<b.y+b.h){inner=true;break}if(inner)continue;cut.add(b.el);gb.push(b);cp+=hole(g,b,a0,b0,a1,b1)}")
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('ok')
